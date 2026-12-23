#include "autostart.h"

#include "../tun/windows/internal.h"
#include "log.h"

#include <sddl.h>
#include <shlobj.h>

#define TASK_NAME "TunD"

/*
 * The task runs with administrator rights, so its program must be in a folder that only
 * administrators can change. The Downloads folder would let any program take over the PC.
 */
static bool install_dir(char *out, size_t size) {
    char base[MAX_PATH];
    if (SHGetFolderPathA(NULL, CSIDL_PROGRAM_FILES, NULL, 0, base) != S_OK) return false;
    snprintf(out, size, "%s\\TunD", base);
    return true;
}

static bool running_dir(char *out, size_t size) {
    DWORD len = GetModuleFileNameA(NULL, out, (DWORD)size);
    if (len == 0 || len >= size) return false;
    char *slash = strrchr(out, '\\');
    if (!slash) return false;
    *slash = '\0';
    return true;
}

static bool copy_program(const char *to_dir) {
    char from_dir[MAX_PATH], from[MAX_PATH + 16], to[MAX_PATH + 16];
    if (!running_dir(from_dir, sizeof(from_dir))) return false;
    if (_stricmp(from_dir, to_dir) == 0) return true;
    CreateDirectoryA(to_dir, NULL);

    if (GetModuleFileNameA(NULL, from, MAX_PATH) == 0) return false;
    snprintf(to, sizeof(to), "%s\\TunD.exe", to_dir);
    if (!CopyFileA(from, to, FALSE)) return false;
    snprintf(from, sizeof(from), "%s\\wintun.dll", from_dir);
    snprintf(to, sizeof(to), "%s\\wintun.dll", to_dir);
    return CopyFileA(from, to, FALSE);
}

static bool current_user_sid(char *out, size_t size) {
    HANDLE token;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    union {
        TOKEN_USER user;
        BYTE bytes[256];
    } info;
    DWORD len = 0;
    char *text = NULL;
    bool ok = GetTokenInformation(token, TokenUser, &info, sizeof(info), &len) &&
              ConvertSidToStringSidA(info.user.User.Sid, &text);
    CloseHandle(token);
    if (!ok) return false;
    snprintf(out, size, "%s", text);
    LocalFree(text);
    return true;
}

/* An XML file, because plain schtasks options stop the task on battery and after three days. */
static bool write_task(const char *path, const char *dir) {
    char sid[192];
    if (!current_user_sid(sid, sizeof(sid))) return false;
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(
        f,
        "<?xml version=\"1.0\"?>\n"
        "<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
        "<Triggers><LogonTrigger><UserId>%s</UserId></LogonTrigger></Triggers>\n"
        "<Principals><Principal id=\"User\"><UserId>%s</UserId>"
        "<LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel>"
        "</Principal></Principals>\n"
        "<Settings><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
        "<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
        "<ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>5</Priority></Settings>\n"
        "<Actions Context=\"User\"><Exec><Command>\"%s\\TunD.exe\"</Command>"
        "<Arguments>--background</Arguments></Exec></Actions>\n"
        "</Task>\n",
        sid, sid, dir);
    return fclose(f) == 0;
}

bool autostart_is_on(void) {
    char path[MAX_PATH + 32], windows[MAX_PATH];
    if (GetWindowsDirectoryA(windows, sizeof(windows)) == 0) return false;
    snprintf(path, sizeof(path), "%s\\System32\\Tasks\\" TASK_NAME, windows);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

bool autostart_set(bool on) {
    if (!on) return run_cmd("schtasks", "/delete /f /tn " TASK_NAME) == 0;

    char dir[MAX_PATH + 16], xml[MAX_PATH + 32], args[MAX_PATH + 128];
    if (!install_dir(dir, sizeof(dir)) || !copy_program(dir)) {
        LOG_ERROR("Could not copy TunD to Program Files. Is wintun.dll next to TunD.exe?");
        return false;
    }
    snprintf(xml, sizeof(xml), "%s\\task.xml", dir);
    if (!write_task(xml, dir)) return false;
    snprintf(args, sizeof(args), "/create /f /tn " TASK_NAME " /xml \"%s\"", xml);
    bool ok = run_cmd("schtasks", args) == 0;
    DeleteFileA(xml);
    return ok;
}

void autostart_refresh_copy(void) {
    char dir[MAX_PATH + 16];
    if (autostart_is_on() && install_dir(dir, sizeof(dir)) && !copy_program(dir))
        LOG_WARN("Could not update the copy of TunD in Program Files.");
}
