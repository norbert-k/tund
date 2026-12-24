#include "log.h"
#include "tui.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#define localtime_r(t, tm) localtime_s((tm), (t))
#else
#include <unistd.h>
#endif

#define LOG_RESET "\033[0m"

extern bool g_tui_active;

static const char *log_level_str[LOG_LEVEL_COUNT] = {"DEBUG", "INFO ", "WARN ", "ERROR"};

static const char *log_level_color[LOG_LEVEL_COUNT] = {"\033[36m", "\033[32m", "\033[33m",
                                                       "\033[31m"};

static bool log_stderr_supports_color(void) {
#ifdef _WIN32
    DWORD mode = 0;
    HANDLE herr = GetStdHandle(STD_ERROR_HANDLE);
    return herr != INVALID_HANDLE_VALUE && GetConsoleMode(herr, &mode);
#else
    return isatty(STDERR_FILENO);
#endif
}

#define RECENT_LINES 300
#define RECENT_WIDTH 256

static pthread_mutex_t recent_lock = PTHREAD_MUTEX_INITIALIZER; /* protects everything below */
static char last_error[256];
static char recent[RECENT_LINES][RECENT_WIDTH];
static unsigned recent_count; /* all messages so far, the oldest ones are overwritten */

static void remember(int level, const struct tm *tm, const char *msg) {
    pthread_mutex_lock(&recent_lock);
    if (level == LOG_LEVEL_ERROR) snprintf(last_error, sizeof(last_error), "%.255s", msg);
    snprintf(recent[recent_count++ % RECENT_LINES], RECENT_WIDTH,
             "%04d-%02d-%02d %02d:%02d:%02d %s %.200s", tm->tm_year + 1900, tm->tm_mon + 1,
             tm->tm_mday, tm->tm_hour, tm->tm_min, tm->tm_sec, log_level_str[level], msg);
    pthread_mutex_unlock(&recent_lock);
}

void log_visit_recent(void (*visit)(void *context, const char *line), void *context) {
    pthread_mutex_lock(&recent_lock);
    unsigned first = recent_count > RECENT_LINES ? recent_count - RECENT_LINES : 0;
    for (unsigned i = first; i < recent_count; i++) visit(context, recent[i % RECENT_LINES]);
    pthread_mutex_unlock(&recent_lock);
}

void log_get_last_error(char *out, size_t size) {
    pthread_mutex_lock(&recent_lock);
    snprintf(out, size, "%s", last_error);
    pthread_mutex_unlock(&recent_lock);
}

void log_msg(enum log_level level, const char *fmt, ...) {
    if ((int)level < g_log_level) return;

    int idx = (level >= 0 && level < LOG_LEVEL_COUNT) ? (int)level : LOG_LEVEL_ERROR;
    char msg[8192];

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    remember(idx, &tm, msg);

    if (g_tui_active && tui_events_active()) {
        tui_add_event(idx, msg);
        return;
    }

    bool color = log_stderr_supports_color();
    fprintf(stderr, "%s[%02d:%02d:%02d] [%s] %s%s\n", color ? log_level_color[idx] : "", tm.tm_hour,
            tm.tm_min, tm.tm_sec, log_level_str[idx], msg, color ? LOG_RESET : "");
}
