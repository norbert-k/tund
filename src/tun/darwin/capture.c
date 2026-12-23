#ifdef __APPLE__

#include "capture.h"

#include "log.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/bpf.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define ETHERNET_HEADER 14
#define UPDATE_SECONDS  5

static int g_fd = -1;
static char g_card[IFNAMSIZ];
static uint32_t g_card_ip; /* network byte order */
static time_t g_next_update;
static uint8_t *g_buf;
static u_int g_buf_size;
static ssize_t g_used, g_at;

/* The address programs use by default, which belongs to the card that shouts go out through. */
static uint32_t default_ip(void) {
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) return 0;
    struct sockaddr_in addr = {.sin_family = AF_INET, .sin_port = htons(9)};
    addr.sin_addr.s_addr = htonl(0x01010101); /* connecting UDP sends nothing */
    socklen_t len = sizeof(addr);
    bool ok = connect(sock, (struct sockaddr *)&addr, sizeof(addr)) == 0 &&
              getsockname(sock, (struct sockaddr *)&addr, &len) == 0;
    close(sock);
    return ok ? addr.sin_addr.s_addr : 0;
}

static bool find_card(char *name, uint32_t *ip) {
    struct ifaddrs *list;
    if (getifaddrs(&list) != 0) return false;
    uint32_t preferred = default_ip();
    bool found = false;
    for (struct ifaddrs *i = list; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
        unsigned need = IFF_UP | IFF_BROADCAST;
        if ((i->ifa_flags & need) != need || strncmp(i->ifa_name, "en", 2) != 0) continue;
        uint32_t card_ip = ((struct sockaddr_in *)(void *)i->ifa_addr)->sin_addr.s_addr;
        if (found && card_ip != preferred) continue;
        snprintf(name, IFNAMSIZ, "%s", i->ifa_name);
        *ip = card_ip;
        found = true;
    }
    freeifaddrs(list);
    return found;
}

void capture_close(void) {
    if (g_fd >= 0) close(g_fd);
    free(g_buf);
    g_fd = -1;
    g_buf = NULL;
    g_used = g_at = 0;
    g_card[0] = '\0';
    g_next_update = 0;
}

static bool open_card(const char *name) {
    char path[32];
    for (int i = 0; i < 256 && g_fd < 0; i++) {
        snprintf(path, sizeof(path), "/dev/bpf%d", i);
        g_fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    }
    if (g_fd < 0) return false;

    /* Ethernet, IPv4, UDP, and sent to 255.255.255.255 or multicast. */
    struct bpf_insn code[] = {
        BPF_STMT(BPF_LD | BPF_H | BPF_ABS, 12),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 0x0800, 0, 7),
        BPF_STMT(BPF_LD | BPF_B | BPF_ABS, 23),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 17, 0, 5),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, 30),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 0xFFFFFFFF, 2, 0),
        BPF_STMT(BPF_ALU | BPF_AND | BPF_K, 0xF0000000),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 0xE0000000, 0, 1),
        BPF_STMT(BPF_RET | BPF_K, 0xFFFF),
        BPF_STMT(BPF_RET | BPF_K, 0),
    };
    struct bpf_program program = {.bf_len = sizeof(code) / sizeof(code[0]), .bf_insns = code};
    struct ifreq request;
    memset(&request, 0, sizeof(request));
    snprintf(request.ifr_name, sizeof(request.ifr_name), "%s", name);
    u_int yes = 1, type = 0;
    return ioctl(g_fd, BIOCIMMEDIATE, &yes) == 0 && ioctl(g_fd, BIOCSETIF, &request) == 0 &&
           ioctl(g_fd, BIOCGDLT, &type) == 0 && type == DLT_EN10MB &&
           ioctl(g_fd, BIOCSETF, &program) == 0 && ioctl(g_fd, BIOCGBLEN, &g_buf_size) == 0 &&
           (g_buf = malloc(g_buf_size)) != NULL;
}

int capture_update(void) {
    time_t now = time(NULL);
    if (now < g_next_update) return g_fd;

    char name[IFNAMSIZ];
    uint32_t ip = 0;
    bool found = find_card(name, &ip);
    if (g_fd >= 0 && (!found || strcmp(name, g_card) != 0)) capture_close();
    if (found && g_fd < 0) {
        if (open_card(name)) {
            snprintf(g_card, sizeof(g_card), "%s", name);
            LOG_DEBUG("Passing on shouts from %s", name);
        } else {
            capture_close();
            LOG_DEBUG("Cannot watch %s for shouts", name);
        }
    }
    g_card_ip = ip;
    g_next_update = now + UPDATE_SECONDS;
    return g_fd;
}

static void write_header_checksum(uint8_t *ip, int header_len) {
    uint32_t sum = 0;
    ip[10] = ip[11] = 0;
    for (int i = 0; i < header_len; i += 2) sum += (uint32_t)(ip[i] << 8 | ip[i + 1]);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    sum = ~sum;
    ip[10] = (uint8_t)(sum >> 8);
    ip[11] = (uint8_t)sum;
}

/* Turns a captured frame into a packet from virt_ip. Returns 0 if it is not for TunD. */
static int convert(const uint8_t *frame, u_int frame_len, uint8_t *buf, int size,
                   uint32_t virt_ip) {
    if (frame_len < ETHERNET_HEADER + 28) return 0;
    const uint8_t *ip = frame + ETHERNET_HEADER;
    int header_len = (ip[0] & 0x0F) * 4;
    int len = ip[2] << 8 | ip[3]; /* the frame can be longer, because of padding */
    if (header_len < 20 || len < header_len + 8 || len > (int)frame_len - ETHERNET_HEADER ||
        len > size)
        return 0;
    if (memcmp(ip + 12, &g_card_ip, 4) != 0) return 0;         /* somebody else shouted */
    if (ip[16] == 224 && ip[17] == 0 && ip[18] == 0) return 0; /* the Mac's own chatter */

    memcpy(buf, ip, (size_t)len);
    memcpy(buf + 12, &virt_ip, 4);
    write_header_checksum(buf, header_len);
    /* The network card fills this in later, so it is not valid yet. 0 means "no checksum". */
    if (((ip[6] & 0x1F) << 8 | ip[7]) == 0) buf[header_len + 6] = buf[header_len + 7] = 0;
    return len;
}

int capture_next(uint8_t *buf, int size, uint32_t virt_ip) {
    if (g_fd < 0) return 0;
    if (g_at >= g_used) {
        g_at = 0;
        g_used = read(g_fd, g_buf, g_buf_size);
        if (g_used <= 0) {
            g_used = 0;
            return 0;
        }
    }
    while (g_at + (ssize_t)sizeof(struct bpf_hdr) <= g_used) {
        struct bpf_hdr header;
        memcpy(&header, g_buf + g_at, sizeof(header));
        const uint8_t *frame = g_buf + g_at + header.bh_hdrlen;
        ssize_t end = g_at + header.bh_hdrlen + (ssize_t)header.bh_caplen;
        g_at += (ssize_t)BPF_WORDALIGN(header.bh_hdrlen + header.bh_caplen);
        if (end > g_used) break;
        int n = convert(frame, header.bh_caplen, buf, size, virt_ip);
        if (n > 0) return n;
    }
    g_at = g_used = 0;
    return 0;
}

#endif /* __APPLE__ */
