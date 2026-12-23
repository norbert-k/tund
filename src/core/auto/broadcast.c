#include "auto.h"

#define BROADCAST_IP (AUTO_VIRT_SUBNET | ~AUTO_NETMASK)

bool auto_is_small_broadcast(uint32_t virt_ip) {
    uint32_t host = ntohl(virt_ip);
    return (host & AUTO_NETMASK) == AUTO_VIRT_SUBNET && (host & 0xFF) == 0xFF &&
           host != BROADCAST_IP;
}

static uint16_t read_u16(const uint8_t *p) {
    return (uint16_t)(p[0] << 8 | p[1]);
}

static void write_u16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

/* Corrects a checksum after one address changed, without reading the whole packet (RFC 1624). */
static void adjust_checksum(uint8_t *checksum, const uint8_t *old_ip, const uint8_t *new_ip) {
    uint32_t sum = (uint16_t)~read_u16(checksum);
    for (int i = 0; i < 4; i += 2)
        sum += (uint32_t)(uint16_t)~read_u16(old_ip + i) + read_u16(new_ip + i);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    write_u16(checksum, (uint16_t)~sum);
}

void auto_make_broadcast(uint8_t *ip_pkt, uint16_t len) {
    uint8_t old_ip[4], new_ip[4];
    uint32_t broadcast = htonl(BROADCAST_IP);
    memcpy(old_ip, ip_pkt + 16, 4);
    memcpy(new_ip, &broadcast, 4);
    memcpy(ip_pkt + 16, new_ip, 4);
    adjust_checksum(ip_pkt + 10, old_ip, new_ip);

    /* UDP also covers the address. Only the first fragment has a UDP header, and 0 means none. */
    uint8_t ihl = (uint8_t)((ip_pkt[0] & 0x0F) * 4);
    bool first_fragment = (read_u16(ip_pkt + 6) & 0x1FFF) == 0;
    if (ip_pkt[9] != 17 || !first_fragment || len < ihl + 8) return;
    uint8_t *udp_checksum = ip_pkt + ihl + 6;
    if (read_u16(udp_checksum) == 0) return;
    adjust_checksum(udp_checksum, old_ip, new_ip);
    if (read_u16(udp_checksum) == 0) write_u16(udp_checksum, 0xFFFF);
}
