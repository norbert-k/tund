#include "service.h"

#include "auto.h"
#include "log.h"
#include "version.h"

#include <stdarg.h>

#ifndef _WIN32
#include <fcntl.h>
#endif

#define RETRY_SECONDS 10
#define REPLY_MAX     (256 * 1024)

static atomic_bool g_on;
static atomic_bool g_off_requested; /* tells "off" apart from the computer shutting down */

/* ---- on/off, remembered across restarts ---- */

static void off_file(char *out, size_t size) {
    snprintf(out, size, "%s/off", service_dir());
}

static bool load_on(void) {
    char path[512];
    off_file(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (f) fclose(f);
    return f == NULL;
}

static void set_on(bool on) {
    char path[512];
    off_file(path, sizeof(path));
    if (on) {
        remove(path);
    } else {
        FILE *f = fopen(path, "w");
        if (f) fclose(f);
        atomic_store(&g_off_requested, true);
    }
    if (on != atomic_load(&g_on)) LOG_INFO("Turned %s from the app.", on ? "on" : "off");
    atomic_store(&g_on, on);
    if (!on) tund_request_stop();
}

/* ---- answers ---- */

typedef struct {
    char *text;
    size_t used;
} reply_t;

static void add(reply_t *reply, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(reply->text + reply->used, REPLY_MAX - reply->used, fmt, args);
    va_end(args);
    if (n > 0 && reply->used + (size_t)n < REPLY_MAX) reply->used += (size_t)n;
}

static void add_string(reply_t *reply, const char *value) {
    add(reply, "\"");
    for (const unsigned char *p = (const unsigned char *)value; *p; p++) {
        if (*p == '"' || *p == '\\')
            add(reply, "\\%c", *p);
        else if (*p < 0x20)
            add(reply, "\\u%04x", *p);
        else
            add(reply, "%c", *p);
    }
    add(reply, "\"");
}

static void build_reply(reply_t *reply) {
    static const char *const names[] = {[AUTO_OFF] = "off",
                                        [AUTO_WAITING] = "waiting",
                                        [AUTO_READY] = "ready",
                                        [AUTO_FAILED] = "failed"};
    static auto_snapshot_t now; /* only used by the thread that answers */
    char ip[TUND_IP_STR_LEN];
    auto_get_snapshot(&now);
    if (!atomic_load(&g_on)) now.status = AUTO_OFF;

    add(reply, "{\"version\":\"" TUND_VERSION "\",\"status\":\"%s\",\"address\":\"%s\",\"error\":",
        names[now.status],
        now.status == AUTO_READY ? ip_to_str_buf(now.virt_ip, ip, sizeof(ip)) : "");
    char error[256] = "";
    if (now.status == AUTO_FAILED) log_get_last_error(error, sizeof(error));
    add_string(reply, error);
    add(reply, ",\"friends\":[");
    for (int i = 0; now.status == AUTO_READY && i < now.friend_count; i++) {
        add(reply, "%s{\"name\":", i ? "," : "");
        add_string(reply, now.friends[i].name);
        add(reply, ",\"address\":\"%s\",\"ping\":%u}",
            ip_to_str_buf(now.friends[i].virt_ip, ip, sizeof(ip)), now.friends[i].rtt_ms);
    }
    add(reply, "]}\n");
}

static void add_log_line(void *context, const char *line) {
    reply_t *reply = context;
    if (reply->text[reply->used - 1] != '[') add(reply, ",");
    add_string(reply, line);
}

static void build_log(reply_t *reply) {
    add(reply, "{\"log\":[");
    log_visit_recent(add_log_line, reply);
    add(reply, "]}\n");
}

static void answer(socket_t client) {
    static char text[REPLY_MAX];
    char line[64];
    size_t used = 0;
    /* The exact first line keeps web pages out: a browser always starts with an HTTP request. */
    while (used < sizeof(line) - 1 && platform_poll_one(client, 1000) > 0) {
        int n = (int)recv(client, line + used, 1, 0);
        if (n <= 0 || line[used] == '\n') break;
        used++;
    }
    line[used] = '\0';

    reply_t reply = {.text = text};
    if (strcmp(line, "tund 1 log") == 0) {
        build_log(&reply);
    } else {
        if (strcmp(line, "tund 1 on") == 0)
            set_on(true);
        else if (strcmp(line, "tund 1 off") == 0)
            set_on(false);
        else if (strcmp(line, "tund 1 status") != 0)
            return;
        build_reply(&reply);
    }
    size_t sent = 0;
    while (sent < reply.used) {
        int n = (int)send(client, text + sent, reply.used - sent, 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void *listen_thread(void *arg) {
    socket_t server = *(socket_t *)arg;
    for (;;) {
        if (platform_poll_one(server, 1000) <= 0) continue;
        socket_t client = accept(server, NULL, NULL);
        if (!sock_valid(client)) continue;
#ifdef SO_NOSIGPIPE
        int no_signal = 1;
        setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &no_signal, sizeof(no_signal));
#endif
        answer(client);
#ifdef _WIN32
        shutdown(client, SD_SEND);
#else
        shutdown(client, SHUT_WR);
#endif
        sock_close(client);
    }
    return NULL;
}

static socket_t open_listener(void) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return SOCK_INVALID;
#endif
    socket_t server = socket(AF_INET, SOCK_STREAM, 0);
    if (!sock_valid(server)) return SOCK_INVALID;
#ifndef _WIN32
    int reuse = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    fcntl(server, F_SETFD, FD_CLOEXEC); /* helper programs must not keep the port open */
#endif
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(SERVICE_PORT)};
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) < 0 || listen(server, 8) < 0) {
        LOG_ERROR("Cannot listen on 127.0.0.1:%d. Is the TunD service already running?",
                  SERVICE_PORT);
        sock_close(server);
        return SOCK_INVALID;
    }
    return server;
}

int service_run(void) {
#ifdef _WIN32
    SetUnhandledExceptionFilter(NULL); /* nobody could see or close its message box */
#endif
    atomic_store(&g_on, load_on());
    static socket_t server;
    server = open_listener();
    if (!sock_valid(server)) return -1;
    pthread_t tid;
    if (pthread_create(&tid, NULL, listen_thread, &server) != 0) return -1;
    pthread_detach(tid);
    LOG_INFO("TunD " TUND_VERSION " started, %s.", atomic_load(&g_on) ? "turned on" : "turned off");

    for (;;) {
        if (atomic_load(&g_on)) {
            bool failed = auto_run() < 0;
            for (int i = 0; failed && i < RETRY_SECONDS && atomic_load(&g_on); i++) {
                if (!tund_is_running()) break;
                platform_sleep(1);
            }
        } else {
            platform_sleep(1);
        }
        if (atomic_exchange(&g_off_requested, false))
            tund_stop_flag_store(&g_running, true);
        else if (!tund_is_running())
            return 0;
    }
}
