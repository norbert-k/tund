#ifdef _WIN32

#include "service.h"

#include "../tun/windows/internal.h"
#include "log.h"

#include <shlobj.h>

#define TASK_NAME "TunD"

static const char *const g_files[] = {"tund-cli.exe", "wintun.dll"};
#define FILE_COUNT (sizeof(g_files) / sizeof(g_files[0]))

const char *service_dir(void) {
    static char dir[MAX_PATH + 16];
    if (!dir[0]) {
        char base[MAX_PATH];
        if (SHGetFolderPathA(NULL, CSIDL_PROGRAM_FILES, NULL, 0, base) != S_OK) return ".";
        snprintf(dir, sizeof(dir), "%s\\TunD", base);
    }
    return dir;
}

static bool running_dir(char *out, size_t size) {
    DWORD len = GetModuleFileNameA(NULL, out, (DWORD)size);
    if (len == 0 || len >= size) return false;
    char *slash = strrchr(out, '\\');
    if (!slash) return false;
    *slash = '\0';
    return true;
}

/* The old service needs a moment to exit before Windows lets go of its files. */
static bool copy_file(const char *from, const char *to) {
    for (int i = 0; i < 20; i++) {
        if (CopyFileA(from, to, FALSE)) return true;
        Sleep(500);
    }
    LOG_ERROR("Cannot copy %s (error %lu).", to, GetLastError());
    return false;
}

static bool copy_program(void) {
    char from_dir[MAX_PATH], from[MAX_PATH + 16], to[MAX_PATH + 32];
    if (!running_dir(from_dir, sizeof(from_dir))) return false;
    if (_stricmp(from_dir, service_dir()) == 0) return true;
    CreateDirectoryA(service_dir(), NULL);
    for (size_t i = 0; i < FILE_COUNT; i++) {
        snprintf(from, sizeof(from), "%s\\%s", from_dir, g_files[i]);
        snprintf(to, sizeof(to), "%s\\%s", service_dir(), g_files[i]);
        if (!copy_file(from, to)) return false;
    }
    return true;
}

/* An XML file, because plain schtasks options stop the task on battery and after three days. */
static bool write_task(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(
        f,
        "<?xml version=\"1.0\"?>\n"
        "<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\n"
        "<Triggers><BootTrigger/></Triggers>\n"
        "<Principals><Principal id=\"System\"><UserId>S-1-5-18</UserId>"
        "<RunLevel>HighestAvailable</RunLevel></Principal></Principals>\n"
        "<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
        "<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
        "<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
        "<ExecutionTimeLimit>PT0S</ExecutionTimeLimit><Priority>5</Priority>"
        "<RestartOnFailure><Interval>PT1M</Interval><Count>999</Count></RestartOnFailure>"
        "</Settings>\n"
        "<Actions Context=\"System\"><Exec><Command>\"%s\\tund-cli.exe\"</Command>"
        "<Arguments>service</Arguments></Exec></Actions>\n"
        "</Task>\n",
        service_dir());
    return fclose(f) == 0;
}

int service_install(void) {
    char xml[MAX_PATH + 32], args[MAX_PATH + 128];
    run_cmd("schtasks", "/end /tn " TASK_NAME);
    if (!copy_program()) return -1;
    snprintf(xml, sizeof(xml), "%s\\task.xml", service_dir());
    if (!write_task(xml)) return -1;
    snprintf(args, sizeof(args), "/create /f /tn " TASK_NAME " /xml \"%s\"", xml);
    int result = run_cmd("schtasks", args);
    DeleteFileA(xml);
    if (result == 0) result = run_cmd("schtasks", "/run /tn " TASK_NAME);
    if (result == 0)
        LOG_INFO("Installed. TunD now runs in the background and starts with Windows.");
    return result;
}

int service_uninstall(void) {
    char path[MAX_PATH + 32];
    run_cmd("schtasks", "/end /tn " TASK_NAME);
    run_cmd("schtasks", "/delete /f /tn " TASK_NAME);
    /* The Windows installer put these files there and removes them itself. */
    char own_dir[MAX_PATH];
    bool installed_by_setup =
        running_dir(own_dir, sizeof(own_dir)) && _stricmp(own_dir, service_dir()) == 0;
    for (size_t i = 0; i < FILE_COUNT && !installed_by_setup; i++) {
        snprintf(path, sizeof(path), "%s\\%s", service_dir(), g_files[i]);
        for (int j = 0; j < 20 && !DeleteFileA(path) && GetLastError() != ERROR_FILE_NOT_FOUND &&
                        GetLastError() != ERROR_PATH_NOT_FOUND;
             j++)
            Sleep(500);
    }
    snprintf(path, sizeof(path), "%s\\off", service_dir());
    DeleteFileA(path);
    RemoveDirectoryA(service_dir());
    return 0;
}

#endif /* _WIN32 */
