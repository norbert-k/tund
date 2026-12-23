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
#define UNIT                                                                                       \
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"                                                 \
    "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "                                      \
    "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"                                        \
    "<plist version=\"1.0\"><dict>\n"                                                              \
    "<key>Label</key><string>" LABEL "</string>\n"                                                 \
    "<key>ProgramArguments</key><array><string>" DIR_PATH                                          \
    "/tund-cli</string><string>service</string></array>\n"                                         \
    "<key>RunAtLoad</key><true/>\n<key>KeepAlive</key><true/>\n"                                   \
    "<key>StandardErrorPath</key><string>/var/log/tund.log</string>\n"                             \
    "</dict></plist>\n"
#else
#define DIR_PATH  "/opt/tund"
#define UNIT_PATH "/etc/systemd/system/tund.service"
#define UNIT                                                                                       \
    "[Unit]\n"                                                                                     \
    "Description=TunD, LAN games over Tailscale\n"                                                 \
    "After=network.target tailscaled.service\n\n"                                                  \
    "[Service]\n"                                                                                  \
    "ExecStartPre=-/sbin/modprobe tun\n"                                                           \
    "ExecStart=" DIR_PATH "/tund-cli service\n"                                                    \
    "Restart=always\nRestartSec=5\n\n"                                                             \
    "[Install]\n"                                                                                  \
    "WantedBy=multi-user.target\n"
#endif

#define PROGRAM DIR_PATH "/tund-cli"

const char *service_dir(void) {
    return DIR_PATH;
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

static bool write_unit(void) {
    FILE *f = fopen(UNIT_PATH, "w");
    if (!f) return false;
    fputs(UNIT, f);
    return fclose(f) == 0 && chmod(UNIT_PATH, 0644) == 0;
}

int service_install(void) {
    char self[1024];
    struct stat info;
    mkdir(DIR_PATH, 0755);
    /* Root runs the program from here, so the folder must belong to root and nobody else. */
    if (lstat(DIR_PATH, &info) != 0 || !S_ISDIR(info.st_mode) || chown(DIR_PATH, 0, 0) != 0 ||
        chmod(DIR_PATH, 0755) != 0) {
        LOG_ERROR("Cannot create %s: %s", DIR_PATH, strerror(errno));
        return -1;
    }
    if (!own_path(self, sizeof(self)) ||
        (strcmp(self, PROGRAM) != 0 && !copy_file(self, PROGRAM))) {
        LOG_ERROR("Cannot copy TunD to %s: %s", PROGRAM, strerror(errno));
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
    unlink(UNIT_PATH);
#else
    RUN("systemctl", "disable", "--now", "tund");
    unlink(UNIT_PATH);
    RUN("systemctl", "daemon-reload");
#endif
    unlink(PROGRAM);
    unlink(DIR_PATH "/off");
    rmdir(DIR_PATH);
    LOG_INFO("Removed.");
    return 0;
}

#endif /* !_WIN32 */
