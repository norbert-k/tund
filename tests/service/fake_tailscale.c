/* Stands in for `tailscale status` where the real Tailscale cannot sign in. */
#include <stdio.h>

int main(void) {
    puts("100.64.1.2  this-pc  me@  windows  -");
    puts("100.64.1.1  friend-pc  friend@  windows  -");
    return 0;
}
