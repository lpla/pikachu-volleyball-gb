#ifndef LINK_H
#define LINK_H
#include <stdint.h>

/* P1 supplies the clock. P2 leaves the next byte in SB and waits for the other end to
 * start the transfer. Neither side blocks the quit button. */
enum { NO_LINK, CLOCK_OWNER, CLOCK_PEER };
enum { OFFLINE, OFFER, CONFIRM, CONNECTED, DISCONNECTED };
enum { WAITING, INPUT_PAIR, LINK_READY, LINK_LOST };
extern uint8_t link_role, link_status, pad2;

void link_begin(uint8_t role);
/* Only the clock owner uses due to decide when to send. Only INPUT_PAIR authorizes a game
 * step using pad and pad2. */
uint8_t exchange(uint8_t due);
void link_stop(void);
#endif
