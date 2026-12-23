#include "auto.h"

#define BROADCAST_IP (AUTO_VIRT_SUBNET | ~AUTO_NETMASK)

bool auto_is_small_broadcast(uint32_t virt_ip) {
    uint32_t host = ntohl(virt_ip);
    return (host & AUTO_NETMASK) == AUTO_VIRT_SUBNET && (host & 0xFF) == 0xFF &&
           host != BROADCAST_IP;
}

void auto_make_broadcast(uint8_t *ip_pkt, uint16_t len) {
    proto_set_dst_ip(ip_pkt, len, htonl(BROADCAST_IP));
}
