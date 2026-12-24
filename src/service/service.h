#ifndef TUND_SERVICE_H
#define TUND_SERVICE_H

/*
 * TunD as a background service. It runs auto mode, starts with the computer, and answers the
 * desktop app on 127.0.0.1. A request is one line, "tund 1 status", "tund 1 on" or "tund 1 off".
 * The answer is one line of JSON with the state after the request. "tund 1 log" gives the last
 * log messages instead.
 */
#define SERVICE_PORT 9910

int service_run(void);

/* Copies TunD to a folder only administrators can change, and starts it now and at every boot. */
int service_install(void);
int service_uninstall(void);

/* Where the service lives and keeps its state. Implemented per platform. */
const char *service_dir(void);

#endif /* TUND_SERVICE_H */
