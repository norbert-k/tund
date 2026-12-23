#include "auto.h"

#include <stdlib.h>

#define STATUS_MAX (256 * 1024)

#ifdef _WIN32
#include <shlobj.h>

/* A fixed path, because TunD runs as Administrator and must not search the current folder. */
static bool read_status(char *buf, size_t size) {
    char folder[MAX_PATH], cmd[MAX_PATH + 64];
    if (SHGetFolderPathA(NULL, CSIDL_PROGRAM_FILES, NULL, 0, folder) != S_OK) return false;
    snprintf(cmd, sizeof(cmd), "\"%s\\Tailscale\\tailscale.exe\" status", folder);

    SECURITY_ATTRIBUTES inherit = {sizeof(inherit), NULL, TRUE};
    HANDLE out_read, out_write;
    if (!CreatePipe(&out_read, &out_write, &inherit, 0)) return false;
    SetHandleInformation(out_read, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si = {.cb = sizeof(si), .dwFlags = STARTF_USESTDHANDLES, .hStdOutput = out_write};
    PROCESS_INFORMATION pi;
    BOOL started =
        CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    CloseHandle(out_write);
    size_t used = 0;
    if (started) {
        DWORD n = 0;
        while (used < size - 1 &&
               ReadFile(out_read, buf + used, (DWORD)(size - 1 - used), &n, NULL) && n > 0)
            used += n;
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    CloseHandle(out_read);
    buf[used] = '\0';
    return started;
}
#else
#define STATUS_COMMAND                                                                             \
    "PATH=\"$PATH:/usr/bin:/usr/sbin:/usr/local/bin:/opt/homebrew/bin:/opt/tailscale\"; "          \
    "PATH=\"$PATH:/home/.tailscale-bin/current:/home/.tailscale/bin\"; "                           \
    "if command -v tailscale >/dev/null; then tailscale status; "                                  \
    "else /Applications/Tailscale.app/Contents/MacOS/Tailscale status; fi 2>/dev/null"

static bool read_status(char *buf, size_t size) {
    FILE *out = popen(STATUS_COMMAND, "r");
    if (!out) return false;
    size_t used = fread(buf, 1, size - 1, out);
    buf[used] = '\0';
    pclose(out);
    return true;
}
#endif

uint32_t auto_virt_ip(uint32_t ts_ip) {
    uint32_t host = ntohl(ts_ip);
    if ((host & AUTO_NETMASK) != AUTO_TS_SUBNET) return 0;
    return htonl(AUTO_VIRT_SUBNET | (host & ~AUTO_NETMASK));
}

uint32_t auto_ts_ip(uint32_t virt_ip) {
    return htonl(AUTO_TS_SUBNET | (ntohl(virt_ip) & ~AUTO_NETMASK));
}

/* Line format: "100.64.1.2  pc  user@  windows  active; direct ..." */
bool auto_parse_status_line(const char *line, auto_device_t *out, bool *can_play) {
    char ip[16];
    int rest = 0;
    memset(out, 0, sizeof(*out));
    if (sscanf(line, "%15s %63s %n", ip, out->name, &rest) != 2 || rest == 0) return false;

    struct in_addr addr;
    if (inet_pton(AF_INET, ip, &addr) != 1 || auto_virt_ip(addr.s_addr) == 0) return false;
    out->ts_ip = addr.s_addr;

    /* Phones cannot run TunD, and contacting them would only drain their battery. */
    static const char *const skip[] = {" iOS ", " android ", " tvOS ", "offline"};
    *can_play = true;
    for (size_t i = 0; i < sizeof(skip) / sizeof(skip[0]); i++)
        if (strstr(line + rest, skip[i])) *can_play = false;
    return true;
}

int auto_list_devices(auto_device_t *self, auto_device_t *peers, int max_peers) {
    char *text = malloc(STATUS_MAX);
    if (!text) return -1;
    if (!read_status(text, STATUS_MAX)) text[0] = '\0';

    bool have_self = false;
    int count = 0;
    for (char *line = text; line && *line;) {
        char *end = strchr(line, '\n');
        if (end) *end = '\0';
        auto_device_t device;
        bool can_play;
        if (auto_parse_status_line(line, &device, &can_play)) {
            if (!have_self) { /* tailscale prints this PC first, even when it is offline */
                *self = device;
                have_self = true;
            } else if (can_play && count < max_peers) {
                peers[count++] = device;
            }
        }
        line = end ? end + 1 : NULL;
    }
    free(text);
    return have_self ? count : -1;
}
