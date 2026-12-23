#ifndef TUND_GUI_AUTOSTART_H
#define TUND_GUI_AUTOSTART_H

#include <stdbool.h>

/*
 * Starts TunD at sign-in through a scheduled task, because the normal startup folder cannot start
 * programs that need administrator rights without asking every time.
 */
bool autostart_is_on(void);
bool autostart_set(bool on);

/* After an update: replaces the installed copy with the running program. */
void autostart_refresh_copy(void);

#endif /* TUND_GUI_AUTOSTART_H */
