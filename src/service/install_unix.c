#ifndef _WIN32

#include "service.h"

#include "log.h"
#include "tund.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>

#ifdef __APPLE__
#include <mach-o/dyld.h>
#define DIR_PATH  "/Library/Application Support/TunD"
#define LABEL     "io.github.norbert-k.tund"
#define UNIT_PATH "/Library/LaunchDaemons/" LABEL ".plist"
#define LOG_PATH  "/var/log/tund.log"
#define LOADED    "/bin/launchctl print system/" LABEL " >/dev/null 2>&1"
#define UNIT                                                                                       \
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"                                                 \
    "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "                                      \
    "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"                                        \
    "<plist version=\"1.0\"><dict>\n"                                                              \
    "<key>Label</key><string>" LABEL "</string>\n"                                                 \
    "<key>ProgramArguments</key><array><string>" DIR_PATH                                          \
    "/tund-cli</string><string>service</string></array>\n"                                         \
    "<key>RunAtLoad</key><true/>\n<key>KeepAlive</key><true/>\n"                                   \
    "<key>StandardErrorPath</key><string>" LOG_PATH "</string>\n"                                  \
    "</dict></plist>\n"
#else
#define UNIT_PATH "/etc/systemd/system/tund.service"
#define UNIT                                                                                       \
    "[Unit]\n"                                                                                     \
    "Description=TunD, LAN games over Tailscale\n"                                                 \
    "After=network.target tailscaled.service\n\n"                                                  \
    "[Service]\n"                                                                                  \
    "ExecStartPre=-/sbin/modprobe tun\n"                                                           \
    "ExecStart=%s/tund-cli service\n"                                                              \
    "Restart=always\nRestartSec=5\n\n"                                                             \
    "[Install]\n"                                                                                  \
    "WantedBy=multi-user.target\n"
#endif

#ifdef __APPLE__
const char *service_dir(void) {
    return DIR_PATH;
}
#else
/*
 * SteamOS replaces the system on every update. /home stays, and so do the files in /etc that are
 * named in this folder.
 */
#define KEEP_DIR  "/etc/atomic-update.conf.d"
#define KEEP_PATH KEEP_DIR "/tund.conf"
#define KEEP                                                                                       \
    UNIT_PATH "\n"                                                                                 \
              "/etc/systemd/system/multi-user.target.wants/tund.service\n" KEEP_PATH "\n"

static bool is_steamos(void) {
    FILE *f = fopen("/etc/os-release", "r");
    if (!f) return false;
    char line[256];
    bool found = false;
    while (!found && fgets(line, sizeof(line), f))
        found = strcmp(line, "ID=steamos\n") == 0 || strcmp(line, "ID=\"steamos\"\n") == 0;
    fclose(f);
    return found;
}

/* Only root can create folders directly in /home, so both places are safe for a root service. */
const char *service_dir(void) {
    static const char *dir;
    if (!dir) dir = is_steamos() ? "/home/.tund" : "/opt/tund";
    return dir;
}
#endif

static const char *program_path(void) {
    static char path[256];
    if (!path[0]) snprintf(path, sizeof(path), "%s/tund-cli", service_dir());
    return path;
}

static int run(const char *const args[]) {
    pid_t pid = fork();
    if (pid == 0) {
        execvp(args[0], (char *const *)args);
        _exit(127);
    }
    int status = -1;
    if (pid < 0 || waitpid(pid, &status, 0) < 0) return -1;
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

#define RUN(...) run((const char *const[]){__VA_ARGS__, NULL})

static bool own_path(char *out, size_t size) {
#ifdef __APPLE__
    uint32_t len = (uint32_t)size;
    return _NSGetExecutablePath(out, &len) == 0;
#else
    ssize_t len = readlink("/proc/self/exe", out, size - 1);
    if (len <= 0) return false;
    out[len] = '\0';
    return true;
#endif
}

/* Writes next to the target and renames, so a running program is never overwritten in place. */
static bool copy_file(const char *from, const char *to) {
    char temp[1024], buf[65536];
    snprintf(temp, sizeof(temp), "%s.new", to);
    int in = open(from, O_RDONLY);
    if (in < 0) return false;
    unlink(temp);
    int out = open(temp, O_WRONLY | O_CREAT | O_EXCL, 0755);
    bool ok = out >= 0;
    ssize_t n = 0;
    while (ok && (n = read(in, buf, sizeof(buf))) > 0) ok = write(out, buf, (size_t)n) == n;
    ok = ok && n == 0 && fchmod(out, 0755) == 0;
    close(in);
    if (out >= 0 && close(out) != 0) ok = false;
    return ok && rename(temp, to) == 0;
}

static bool write_file(const char *path, const char *text) {
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fputs(text, f);
    return fclose(f) == 0 && chmod(path, 0644) == 0;
}

static bool write_unit(void) {
#ifdef __APPLE__
    return write_file(UNIT_PATH, UNIT);
#else
    char unit[1024];
    snprintf(unit, sizeof(unit), UNIT, service_dir());
    if (is_steamos()) {
        mkdir(KEEP_DIR, 0755);
        if (!write_file(KEEP_PATH, KEEP)) return false;
    }
    return write_file(UNIT_PATH, unit);
#endif
}

int service_install(void) {
    char self[1024];
    struct stat info;
    const char *dir = service_dir();
    const char *program = program_path();
    mkdir(dir, 0755);
    /* Root runs the program from here, so the folder must belong to root and nobody else. */
    if (lstat(dir, &info) != 0 || !S_ISDIR(info.st_mode) || chown(dir, 0, 0) != 0 ||
        chmod(dir, 0755) != 0) {
        LOG_ERROR("Cannot create %s: %s", dir, strerror(errno));
        return -1;
    }
    if (!own_path(self, sizeof(self)) ||
        (strcmp(self, program) != 0 && !copy_file(self, program))) {
        LOG_ERROR("Cannot copy TunD to %s: %s", program, strerror(errno));
        return -1;
    }
    if (!write_unit()) {
        LOG_ERROR("Cannot write %s: %s", UNIT_PATH, strerror(errno));
        return -1;
    }
#ifdef __APPLE__
    RUN("/bin/launchctl", "bootout", "system/" LABEL);
    int result = -1;
    /* The old copy needs a moment to stop before launchd accepts the new one. */
    for (int i = 0; i < 10 && result != 0; i++) {
        if (i) sleep(1);
        result = RUN("/bin/launchctl", "bootstrap", "system", UNIT_PATH);
    }
#else
    int result = RUN("systemctl", "daemon-reload");
    if (result == 0) result = RUN("systemctl", "enable", "tund");
    if (result == 0) result = RUN("systemctl", "restart", "tund");
#endif
    if (result != 0) {
        LOG_ERROR("Cannot start the TunD service.");
        return -1;
    }
    LOG_INFO("Installed. TunD now runs in the background and starts with the computer.");
    return 0;
}

int service_uninstall(void) {
#ifdef __APPLE__
    RUN("/bin/launchctl", "bootout", "system/" LABEL);
    /* bootout can return while the service is still stopping. */
    for (int i = 0; i < 20 && RUN("/bin/sh", "-c", LOADED) == 0; i++) sleep(1);
    unlink(UNIT_PATH);
    unlink(LOG_PATH);
#else
    RUN("systemctl", "disable", "--now", "tund");
    unlink(UNIT_PATH);
    unlink(KEEP_PATH);
    RUN("systemctl", "daemon-reload");
#endif
    char off[256];
    unlink(program_path());
    snprintf(off, sizeof(off), "%s/off", service_dir());
    unlink(off);
    rmdir(service_dir());
    LOG_INFO("Removed.");
    return 0;
}

#endif /* !_WIN32 */
