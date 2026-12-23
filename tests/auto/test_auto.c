#include "../../src/core/auto/auto.h"
#include "sitest.h"

static uint32_t ip(const char *text) {
    struct in_addr addr;
    return inet_pton(AF_INET, text, &addr) == 1 ? addr.s_addr : 0;
}

static void test_address_mapping(void) {
    CHECK(auto_virt_ip(ip("100.64.1.2")) == ip("10.64.1.2"));
    CHECK(auto_virt_ip(ip("100.127.254.9")) == ip("10.127.254.9"));
    CHECK(auto_virt_ip(ip("100.128.0.1")) == 0);
    CHECK(auto_virt_ip(ip("192.168.1.5")) == 0);
    CHECK(auto_ts_ip(ip("10.84.175.57")) == ip("100.84.175.57"));
}

static void test_status_lines(void) {
    auto_device_t d;
    bool can_play = false;
    CHECK(
        auto_parse_status_line("100.64.1.2      pc        me@      windows -  \n", &d, &can_play) &&
        can_play);
    CHECK(d.ts_ip == ip("100.64.1.2") && strcmp(d.name, "pc") == 0);
    CHECK(auto_parse_status_line(
              "100.64.1.1  friend-pc  f@  linux  active; direct 1.2.3.4:41641, tx 1 rx 2\n", &d,
              &can_play) &&
          can_play);
    CHECK(auto_parse_status_line("100.64.1.5  offline-pc  k@  windows  -\n", &d, &can_play) &&
          can_play);
    CHECK(auto_parse_status_line("100.64.1.3  deck  me@  linux  offline, last seen 2d ago\n", &d,
                                 &can_play) &&
          !can_play);
    CHECK(auto_parse_status_line("100.64.1.3  deck  me@  linux  idle; offline\n", &d, &can_play) &&
          !can_play);
    CHECK(auto_parse_status_line("100.90.106.8  iphone  me@  iOS  -\n", &d, &can_play) &&
          !can_play);
    CHECK(auto_parse_status_line("100.90.106.9  pixel  me@  android  -\n", &d, &can_play) &&
          !can_play);
    CHECK(!auto_parse_status_line("\n", &d, &can_play));
    CHECK(!auto_parse_status_line("# Health check:\n", &d, &can_play));
    CHECK(!auto_parse_status_line("Tailscale is stopped.\n", &d, &can_play));
}

/* Sums 16-bit words. A packet with a correct checksum gives 0xFFFF. */
static uint32_t sum_words(uint32_t sum, const uint8_t *data, int len) {
    for (int i = 0; i < len; i += 2) sum += (uint32_t)(data[i] << 8 | data[i + 1]);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return sum;
}

static bool checksums_ok(const uint8_t *pkt, int len) {
    uint32_t udp = sum_words(17 + (uint32_t)(len - 20), pkt + 12, 8); /* pseudo header */
    return sum_words(0, pkt, 20) == 0xFFFF && sum_words(udp, pkt + 20, len - 20) == 0xFFFF;
}

static void test_small_broadcast(void) {
    CHECK(auto_is_small_broadcast(ip("10.64.1.255")));
    CHECK(!auto_is_small_broadcast(ip("10.64.1.2")));
    CHECK(!auto_is_small_broadcast(ip("10.127.255.255")));
    CHECK(!auto_is_small_broadcast(ip("192.168.1.255")));

    for (int seed = 0; seed < 2000; seed++) {
        uint8_t pkt[36] = {0x45, 0, 0, 36, 0, 1, 0, 0, 64, 17};
        uint32_t src = ip("10.64.1.2"), dst = htonl(0x0A4000FFU + ((uint32_t)seed << 8));
        memcpy(pkt + 12, &src, 4);
        memcpy(pkt + 16, &dst, 4);
        pkt[25] = 16; /* UDP length */
        for (int i = 28; i < 36; i++) pkt[i] = (uint8_t)(seed * i >> 3);
        uint32_t sum = ~sum_words(0, pkt, 20) & 0xFFFF;
        pkt[10] = (uint8_t)(sum >> 8), pkt[11] = (uint8_t)sum;
        sum = ~sum_words(sum_words(17 + 16, pkt + 12, 8), pkt + 20, 16) & 0xFFFF;
        if (sum == 0) sum = 0xFFFF;
        pkt[26] = (uint8_t)(sum >> 8), pkt[27] = (uint8_t)sum;

        bool before = checksums_ok(pkt, sizeof(pkt));
        auto_make_broadcast(pkt, sizeof(pkt));
        uint32_t now;
        memcpy(&now, pkt + 16, 4);
        if (!before || !checksums_ok(pkt, sizeof(pkt)) || now != ip("10.127.255.255")) {
            CHECK(!"checksum is wrong after the change");
            return;
        }
    }
}

int main(void) {
    test_small_broadcast();
    test_address_mapping();
    test_status_lines();
    return sitest_finish("auto mode tests");
}
