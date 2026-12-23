#ifndef TUND_AUTO_H
#define TUND_AUTO_H

#include "tund.h"

/*
 * Auto mode: a virtual LAN for every PC on a tailnet that runs TunD, with no server, key or setup.
 *
 * Every Tailscale address 100.64.0.0/10 maps to one address in 10.64.0.0/10 (100.64.1.2 becomes
 * 10.64.1.2), so addresses never clash and nobody has to hand them out. Packets go directly from
 * PC to PC. Tailscale encrypts them and proves who sent them.
 */

#define AUTO_TS_SUBNET   0x64400000U /* 100.64.0.0 */
#define AUTO_VIRT_SUBNET 0x0A400000U /* 10.64.0.0 */
#define AUTO_NETMASK     0xFFC00000U /* /10 */
#define AUTO_HDR_SIZE    4
#define AUTO_MTU         (1280 - 28 - AUTO_HDR_SIZE) /* fits in Tailscale's MTU */
#define AUTO_MAX_PEERS   256

typedef struct {
    uint32_t ts_ip; /* network byte order */
    char name[64];
} auto_device_t;

/* Addresses in network byte order. auto_virt_ip returns 0 if ts_ip is not a Tailscale address. */
uint32_t auto_virt_ip(uint32_t ts_ip);
uint32_t auto_ts_ip(uint32_t virt_ip);

/*
 * Reads one line of `tailscale status`. Returns false if the line is not a device. can_play is
 * false for phones and offline devices.
 */
bool auto_parse_status_line(const char *line, auto_device_t *out, bool *can_play);

/* Runs `tailscale status`. Returns the number of other PCs, or -1 if Tailscale is not connected. */
int auto_list_devices(auto_device_t *self, auto_device_t *peers, int max_peers);

/*
 * Some games assume that every network is a /24 and shout to 10.64.1.255 instead of the real
 * broadcast address. True for such an address.
 */
bool auto_is_small_broadcast(uint32_t virt_ip);

/* Points an IPv4 packet at the real broadcast address and corrects its checksums. */
void auto_make_broadcast(uint8_t *ip_pkt, uint16_t len);

typedef enum { AUTO_OFF, AUTO_WAITING, AUTO_READY, AUTO_FAILED } auto_status_t;

typedef struct {
    char name[64];
    uint32_t virt_ip; /* network byte order */
    unsigned rtt_ms;
} auto_friend_t;

typedef struct {
    auto_status_t status;
    uint32_t virt_ip; /* network byte order */
    int friend_count;
    auto_friend_t friends[AUTO_MAX_PEERS];
} auto_snapshot_t;

/* Runs until tund_request_stop(), and reconnects by itself when Tailscale comes and goes. */
int auto_run(void);

/* What a user interface needs to show. Safe to call from any thread at any time. */
void auto_get_snapshot(auto_snapshot_t *out);

#endif /* TUND_AUTO_H */
