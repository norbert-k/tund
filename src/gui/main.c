/* TunD for Windows: a small window and a tray icon around auto mode (src/core/auto). */

#include "auto.h"
#include "autostart.h"
#include "../tun/windows/internal.h"
#include "log.h"
#include "resource.h"

#include <commctrl.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wchar.h>

#define WINDOW_CLASS L"TunDWindow"
#define SETTINGS_KEY L"Software\\TunD"

#define WM_APP_TRAY   (WM_APP + 1)
#define WM_APP_SHOW   (WM_APP + 2)
#define WM_APP_FAILED (WM_APP + 3)

#define WIDTH    400
#define HEIGHT   500
#define HEADER   92
#define PADDING  20
#define TIMER_ID 1

#define HINT_TEXT                                                                                  \
    L"When a friend shows up, open your game's LAN mode.\r\nDouble-click a friend to copy their "  \
    L"address."

enum { ID_LIST = 100, ID_AUTOSTART, ID_PRIVATE, ID_POWER, ID_COPY, ID_OPEN, ID_LOG, ID_QUIT };

#define COLOR_GREEN RGB(22, 140, 72)
#define COLOR_AMBER RGB(190, 120, 0)
#define COLOR_RED   RGB(196, 43, 28)
#define COLOR_GRAY  RGB(110, 110, 110)

int g_log_level = LOG_LEVEL_INFO;
bool g_tui_active = false;
bool g_json_events_active = false;
time_t g_start_time = 0;
tund_stop_flag_t g_running = ATOMIC_VAR_INIT(false);
uint8_t g_crypto_key[TUND_KEY_SIZE];

static HWND g_window, g_list, g_hint, g_autostart, g_private, g_power, g_copy;
static HFONT g_font, g_title_font;
static UINT g_dpi = 96;
static UINT g_taskbar_created;
static bool g_visible;
static int g_hint_seconds; /* until the normal hint comes back */
static auto_snapshot_t g_shown;
static wchar_t g_log_path[MAX_PATH + 32];

/* ---- engine ---- */

static pthread_t g_engine;
static bool g_engine_started;

static void *engine_thread(void *arg) {
    (void)arg;
    if (auto_run() < 0) PostMessageW(g_window, WM_APP_FAILED, 0, 0);
    return NULL;
}

static bool engine_on(void) {
    return g_engine_started && tund_is_running();
}

static void engine_stop(void) {
    if (!g_engine_started) return;
    tund_request_stop();
    pthread_join(g_engine, NULL);
    g_engine_started = false;
}

static void engine_start(void) {
    engine_stop();
    tund_stop_flag_store(&g_running, true);
    g_engine_started = pthread_create(&g_engine, NULL, engine_thread, NULL) == 0;
}

/* ---- settings ---- */

static bool private_is_on(void) {
    DWORD value = 0, size = sizeof(value);
    RegGetValueW(HKEY_LOCAL_MACHINE, SETTINGS_KEY, L"PrivateNetwork", RRF_RT_REG_DWORD, NULL,
                 &value, &size);
    return value != 0;
}

/* Windows recognises a new network a few seconds after the card appears, so this waits for it. */
static void *apply_private_thread(void *arg) {
    (void)arg;
    char args[512];
    snprintf(args, sizeof(args),
             "-NoProfile -NonInteractive -Command \"for ($i = 0; $i -lt 10; $i++) { "
             "$p = Get-NetConnectionProfile -InterfaceAlias Tund -ErrorAction SilentlyContinue; "
             "if ($p) { $p | Set-NetConnectionProfile -NetworkCategory %s; exit 0 }; "
             "Start-Sleep 3 }; exit 1\"",
             private_is_on() ? "Private" : "Public");
    if (run_cmd("WindowsPowerShell\\v1.0\\powershell", args) < 0)
        LOG_WARN("Could not change the network type of the TunD card.");
    return NULL;
}

static void apply_private(void) {
    pthread_t tid;
    if (pthread_create(&tid, NULL, apply_private_thread, NULL) == 0) pthread_detach(tid);
}

static void save_private(bool on) {
    DWORD value = on;
    RegSetKeyValueW(HKEY_LOCAL_MACHINE, SETTINGS_KEY, L"PrivateNetwork", REG_DWORD, &value,
                    sizeof(value));
}

/* ---- drawing helpers ---- */

static int px(int value) {
    return MulDiv(value, (int)g_dpi, 96);
}

static void to_wide(const char *text, wchar_t *out, int size) {
    if (MultiByteToWideChar(CP_UTF8, 0, text, -1, out, size) == 0) out[0] = L'\0';
}

static void ip_text(uint32_t ip, wchar_t *out, int size) {
    char text[TUND_IP_STR_LEN];
    to_wide(ip_to_str_buf(ip, text, sizeof(text)), out, size);
}

static COLORREF describe(const auto_snapshot_t *s, wchar_t *title, wchar_t *detail, int size) {
    wchar_t ip[32];
    if (s->status == AUTO_READY) {
        ip_text(s->virt_ip, ip, 32);
        wcscpy(title, L"Ready to play");
        swprintf(detail, (size_t)size, L"Your address: %ls", ip);
        return COLOR_GREEN;
    }
    if (s->status == AUTO_WAITING) {
        wcscpy(title, L"Waiting for Tailscale");
        wcscpy(detail, L"Open Tailscale and make sure it is connected.");
        return COLOR_AMBER;
    }
    if (s->status == AUTO_FAILED) {
        char error[256];
        log_get_last_error(error, sizeof(error));
        wcscpy(title, L"Could not start");
        to_wide(error, detail, size);
        return COLOR_RED;
    }
    wcscpy(title, L"TunD is off");
    wcscpy(detail, L"Turn it on to play with friends.");
    return COLOR_GRAY;
}

static void paint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    wchar_t title[64], detail[256];
    COLORREF color = describe(&g_shown, title, detail, 256);

    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g_title_font);
    SetTextColor(dc, color);
    RECT dot = {px(PADDING), px(16), px(PADDING + 24), px(46)};
    DrawTextW(dc, L"\x25CF", -1, &dot, DT_SINGLELINE | DT_VCENTER);
    SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
    RECT line = {px(PADDING + 26), px(16), px(WIDTH - PADDING), px(46)};
    DrawTextW(dc, title, -1, &line, DT_SINGLELINE | DT_VCENTER);

    SelectObject(dc, g_font);
    SetTextColor(dc, COLOR_GRAY);
    RECT text = {px(PADDING), px(50), px(WIDTH - PADDING), px(HEADER)};
    DrawTextW(dc, detail, -1, &text, DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);
    EndPaint(hwnd, &ps);
}

/* ---- tray ---- */

static NOTIFYICONDATAW tray_data(void) {
    NOTIFYICONDATAW data = {.cbSize = sizeof(data), .hWnd = g_window, .uID = 1};
    return data;
}

static void tray_update(DWORD action) {
    wchar_t title[64], detail[256];
    describe(&g_shown, title, detail, 256);
    NOTIFYICONDATAW data = tray_data();
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = WM_APP_TRAY;
    data.hIcon =
        LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_TUND), IMAGE_ICON,
                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    if (g_shown.status == AUTO_READY)
        swprintf(data.szTip, 128, L"TunD: %d %ls online", g_shown.friend_count,
                 g_shown.friend_count == 1 ? L"friend" : L"friends");
    else
        swprintf(data.szTip, 128, L"TunD: %ls", title);
    Shell_NotifyIconW(action, &data);
}

static void tray_notify(const wchar_t *text) {
    NOTIFYICONDATAW data = tray_data();
    data.uFlags = NIF_INFO;
    data.dwInfoFlags = NIIF_NONE;
    wcscpy(data.szInfoTitle, L"TunD");
    swprintf(data.szInfo, 256, L"%ls", text);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

static void show_window(void) {
    g_visible = true;
    ShowWindow(g_window, IsIconic(g_window) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(g_window);
}

static void tray_menu(void) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_OPEN, L"Open TunD");
    AppendMenuW(menu, MF_STRING, ID_POWER, engine_on() ? L"Turn off" : L"Turn on");
    AppendMenuW(menu, MF_STRING, ID_LOG, L"Show log");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, ID_QUIT, L"Quit");
    SetMenuDefaultItem(menu, ID_OPEN, FALSE);
    POINT at;
    GetCursorPos(&at);
    SetForegroundWindow(g_window); /* otherwise the menu does not close on a click elsewhere */
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, g_window, NULL);
    DestroyMenu(menu);
}

/* ---- window ---- */

static void copy_address(uint32_t ip) {
    wchar_t text[32];
    ip_text(ip, text, 32);
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory) return;
    memcpy(GlobalLock(memory), text, bytes);
    GlobalUnlock(memory);
    if (!OpenClipboard(g_window)) {
        GlobalFree(memory);
        return;
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, memory)) GlobalFree(memory);
    CloseClipboard();
    wchar_t hint[64];
    swprintf(hint, 64, L"Copied %ls", text);
    SetWindowTextW(g_hint, hint);
    g_hint_seconds = 4;
}

static void set_cell(int row, int column, const wchar_t *text) {
    wchar_t current[80];
    ListView_GetItemText(g_list, row, column, current, 80);
    if (wcscmp(current, text) != 0) ListView_SetItemText(g_list, row, column, (LPWSTR)text);
}

static bool was_shown(uint32_t virt_ip) {
    for (int i = 0; i < g_shown.friend_count; i++)
        if (g_shown.friends[i].virt_ip == virt_ip) return true;
    return false;
}

static void refresh(void) {
    static auto_snapshot_t now;
    auto_get_snapshot(&now);
    if (!engine_on() && now.status != AUTO_FAILED) now.status = AUTO_OFF;

    for (int i = 0; i < now.friend_count; i++) {
        const auto_friend_t *f = &now.friends[i];
        wchar_t name[64], ip[32], ping[32];
        to_wide(f->name, name, 64);
        ip_text(f->virt_ip, ip, 32);
        swprintf(ping, 32, L"%u ms", f->rtt_ms);
        if (i >= ListView_GetItemCount(g_list)) {
            LVITEMW item = {.mask = LVIF_TEXT, .iItem = i, .pszText = name};
            SendMessageW(g_list, LVM_INSERTITEMW, 0, (LPARAM)&item);
        }
        set_cell(i, 0, name);
        set_cell(i, 1, ip);
        set_cell(i, 2, ping);
        if (!g_visible && !was_shown(f->virt_ip)) {
            wchar_t text[96];
            swprintf(text, 96, L"%ls is ready to play", name);
            tray_notify(text);
        }
    }
    while (ListView_GetItemCount(g_list) > now.friend_count)
        ListView_DeleteItem(g_list, ListView_GetItemCount(g_list) - 1);

    bool header_changed = now.status != g_shown.status || now.virt_ip != g_shown.virt_ip;
    bool tip_changed = header_changed || now.friend_count != g_shown.friend_count;
    bool became_ready = now.status == AUTO_READY && g_shown.status != AUTO_READY;
    g_shown = now;
    if (tip_changed) tray_update(NIM_MODIFY);
    if (header_changed) {
        RECT header = {0, 0, px(WIDTH), px(HEADER)};
        InvalidateRect(g_window, &header, TRUE);
        SetWindowTextW(g_power, engine_on() ? L"Turn off" : L"Turn on");
        EnableWindow(g_copy, now.status == AUTO_READY);
    }
    if (became_ready && private_is_on()) apply_private();
}

static HWND add_control(const wchar_t *cls, const wchar_t *text, DWORD style, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, g_window,
                           (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
}

static void add_column(int index, const wchar_t *text) {
    LVCOLUMNW column = {.mask = LVCF_TEXT, .pszText = (LPWSTR)text};
    SendMessageW(g_list, LVM_INSERTCOLUMNW, (WPARAM)index, (LPARAM)&column);
}

static void layout(void) {
    if (g_font) DeleteObject(g_font);
    if (g_title_font) DeleteObject(g_title_font);
    g_font = CreateFontW(-px(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                         CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_title_font = CreateFontW(-px(22), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                               CLEARTYPE_QUALITY, 0, L"Segoe UI");

    int inner = WIDTH - 2 * PADDING;
    struct {
        HWND hwnd;
        int x, y, w, h;
    } items[] = {
        {g_list, PADDING, HEADER, inner, 200},  {g_hint, PADDING, 302, inner, 42},
        {g_autostart, PADDING, 358, inner, 24}, {g_private, PADDING, 388, inner, 24},
        {g_power, PADDING, 440, 110, 34},       {g_copy, PADDING + 120, 440, 160, 34},
    };
    for (size_t i = 0; i < sizeof(items) / sizeof(items[0]); i++) {
        MoveWindow(items[i].hwnd, px(items[i].x), px(items[i].y), px(items[i].w), px(items[i].h),
                   TRUE);
        SendMessageW(items[i].hwnd, WM_SETFONT, (WPARAM)g_font, TRUE);
    }
    ListView_SetColumnWidth(g_list, 0, px(170));
    ListView_SetColumnWidth(g_list, 1, px(110));
    ListView_SetColumnWidth(g_list, 2, LVSCW_AUTOSIZE_USEHEADER); /* fills the rest */
}

static void create_controls(void) {
    g_list = add_control(WC_LISTVIEWW, L"Friends",
                         WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_NOSORTHEADER,
                         ID_LIST);
    ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    add_column(0, L"Friend");
    add_column(1, L"Address");
    add_column(2, L"Ping");
    g_hint = add_control(WC_STATICW, HINT_TEXT, SS_NOPREFIX, 0);
    g_autostart =
        add_control(WC_BUTTONW, L"&Start with Windows", WS_TABSTOP | BS_CHECKBOX, ID_AUTOSTART);
    g_private = add_control(WC_BUTTONW, L"&Trust friends like a home network (firewall)",
                            WS_TABSTOP | BS_CHECKBOX, ID_PRIVATE);
    g_power = add_control(WC_BUTTONW, L"Turn on", WS_TABSTOP, ID_POWER);
    g_copy = add_control(WC_BUTTONW, L"&Copy my address", WS_TABSTOP | WS_DISABLED, ID_COPY);
    Button_SetCheck(g_autostart, autostart_is_on() ? BST_CHECKED : BST_UNCHECKED);
    Button_SetCheck(g_private, private_is_on() ? BST_CHECKED : BST_UNCHECKED);
}

static void toggle_autostart(void) {
    bool on = !autostart_is_on();
    HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    bool ok = autostart_set(on);
    SetCursor(old);
    if (!ok) {
        char error[256];
        wchar_t text[256];
        log_get_last_error(error, sizeof(error));
        to_wide(error, text, 256);
        MessageBoxW(g_window, text, L"Could not change auto-start", MB_ICONWARNING);
    }
    Button_SetCheck(g_autostart, autostart_is_on() ? BST_CHECKED : BST_UNCHECKED);
}

static void toggle_private(void) {
    bool on = !private_is_on();
    if (on && MessageBoxW(g_window,
                          L"Windows will treat the TunD network like your home network. Games that "
                          L"only allow private networks will work, but everyone on your Tailscale "
                          L"network who runs TunD can also reach other things you share, such as "
                          L"shared folders.\n\nTurn this on only if you trust them.",
                          L"Trust friends like a home network?",
                          MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
        return;
    save_private(on);
    Button_SetCheck(g_private, on ? BST_CHECKED : BST_UNCHECKED);
    if (g_shown.status == AUTO_READY) apply_private();
}

static void command(int id) {
    if (id == ID_AUTOSTART) toggle_autostart();
    if (id == ID_PRIVATE) toggle_private();
    if (id == ID_COPY) copy_address(g_shown.virt_ip);
    if (id == ID_OPEN) show_window();
    if (id == ID_LOG) ShellExecuteW(NULL, L"open", L"notepad.exe", g_log_path, NULL, SW_SHOW);
    if (id == ID_QUIT) DestroyWindow(g_window);
    if (id == ID_POWER) {
        EnableWindow(g_power, FALSE);
        if (engine_on())
            engine_stop();
        else
            engine_start();
        EnableWindow(g_power, TRUE);
        SetFocus(g_power);
        refresh();
    }
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == g_taskbar_created && msg != 0) { /* Explorer restarted */
        tray_update(NIM_ADD);
        return 0;
    }
    switch (msg) {
    case WM_CREATE:
        g_window = hwnd;
        create_controls();
        layout();
        SetTimer(hwnd, TIMER_ID, 1000, NULL);
        return 0;
    case WM_TIMER:
        if (g_hint_seconds > 0 && --g_hint_seconds == 0) SetWindowTextW(g_hint, HINT_TEXT);
        refresh();
        return 0;
    case WM_PAINT:
        paint(hwnd);
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)wparam, GetSysColor(COLOR_WINDOW));
        SetTextColor((HDC)wparam,
                     (HWND)lparam == g_hint ? COLOR_GRAY : GetSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_COMMAND:
        command(LOWORD(wparam));
        return 0;
    case WM_NOTIFY: {
        const NMHDR *header = (const NMHDR *)lparam;
        if (header->idFrom == ID_LIST && (header->code == NM_DBLCLK || header->code == NM_RETURN)) {
            int row = ListView_GetNextItem(g_list, -1, LVNI_SELECTED);
            if (row >= 0 && row < g_shown.friend_count) copy_address(g_shown.friends[row].virt_ip);
        }
        return 0;
    }
    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)lparam;
        g_dpi = HIWORD(wparam);
        SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        InvalidateRect(hwnd, NULL, TRUE);
        return 0;
    }
    case WM_CLOSE: {
        static bool told;
        ShowWindow(hwnd, SW_HIDE);
        g_visible = false;
        if (!told) tray_notify(L"Still running here. Right-click the icon to quit.");
        told = true;
        return 0;
    }
    case WM_APP_TRAY:
        if (LOWORD(lparam) == WM_LBUTTONUP) show_window();
        if (LOWORD(lparam) == WM_RBUTTONUP) tray_menu();
        return 0;
    case WM_APP_SHOW:
        show_window();
        return 0;
    case WM_APP_FAILED:
        tund_request_stop();
        refresh();
        show_window();
        return 0;
    case WM_ENDSESSION:
        if (wparam) engine_stop();
        return 0;
    case WM_DESTROY: {
        KillTimer(hwnd, TIMER_ID);
        NOTIFYICONDATAW data = tray_data();
        Shell_NotifyIconW(NIM_DELETE, &data);
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

/* The log starts fresh each time and stays small: only events are written, never packets. */
static void open_log(void) {
    wchar_t folder[MAX_PATH];
    if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, folder) != S_OK) return;
    swprintf(g_log_path, MAX_PATH + 32, L"%ls\\TunD", folder);
    CreateDirectoryW(g_log_path, NULL);
    wcscat(g_log_path, L"\\tund.log");
    if (_wfreopen(g_log_path, L"w", stderr)) setvbuf(stderr, NULL, _IONBF, 0);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    (void)previous;
    (void)show;
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    bool background = wcsstr(args, L"--background") != NULL;

    CreateMutexW(NULL, TRUE, L"TunD-app");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(WINDOW_CLASS, NULL);
        if (other) {
            AllowSetForegroundWindow(ASFW_ANY);
            PostMessageW(other, WM_APP_SHOW, 0, 0);
        }
        return 0;
    }

    open_log();
    g_start_time = time(NULL);
    autostart_refresh_copy();
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);

    HDC screen = GetDC(NULL);
    g_dpi = (UINT)GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);

    WNDCLASSEXW cls = {.cbSize = sizeof(cls),
                       .lpfnWndProc = window_proc,
                       .hInstance = instance,
                       .hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_TUND)),
                       .hCursor = LoadCursor(NULL, IDC_ARROW),
                       .hbrBackground = GetSysColorBrush(COLOR_WINDOW),
                       .lpszClassName = WINDOW_CLASS};
    RegisterClassExW(&cls);
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT size = {0, 0, px(WIDTH), px(HEIGHT)};
    AdjustWindowRect(&size, style, FALSE);
    if (!CreateWindowExW(0, WINDOW_CLASS, L"TunD", style, CW_USEDEFAULT, CW_USEDEFAULT,
                         size.right - size.left, size.bottom - size.top, NULL, NULL, instance,
                         NULL))
        return 1;

    /* Explorer runs without administrator rights, so its message must be let through. */
    g_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(g_window, g_taskbar_created, MSGFLT_ALLOW, NULL);
    tray_update(NIM_ADD);
    engine_start();
    if (!background) show_window();
    refresh();

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(g_window, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    engine_stop();
    return 0;
}
