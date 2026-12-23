#ifndef TUND_CAPTURE_H
#define TUND_CAPTURE_H

#include <stdint.h>

/*
 * macOS always sends 255.255.255.255 and multicast through the normal network card, never through
 * a tunnel. This picks up what programs on this Mac shout there, so TunD can pass it on.
 */

/* Returns a descriptor to poll, or -1. Cheap to call often: it follows network changes. */
int capture_update(void);

/* The next shout as an IPv4 packet that comes from virt_ip (network byte order), or 0. */
int capture_next(uint8_t *buf, int size, uint32_t virt_ip);

void capture_close(void);

#endif /* TUND_CAPTURE_H */
