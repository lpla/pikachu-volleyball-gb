#include <gb/gb.h>
#include "link.h"
#include "game.h"

/* Each peer shifts one byte out as it shifts another in. At 8192 bits/s this takes 4096
 * T-cycles. P1 uses the internal clock and can finish even with no cable. P2 checks SC on
 * the next refresh and never spins waiting for an external clock.
 *
 *   P1                   P2       Meaning
 *   1101 rrpp    <-->    5a       Rate index rr and score index pp
 *   c3           <-->    a6       Acknowledge and start
 *   01sb dddd    <-->    01sb dddd    Start, smash, four directions
 *
 * Both sides simulate the pair just exchanged. The newly sampled command goes into the
 * NEXT byte. One tick of latency lets the LCDs start out of phase. */
enum {
    OFFER_HEADER = 0xd0,
    PEER_HELLO = 0x5a,
    START_PAIR = 0xc3,
    PEER_ACK = 0xa6,
    INPUT_HEADER = 0x40,
    INPUT_MASK = 0xc0,
    HIT_BIT = 16,
    START_BIT = 32,
    DIRECTIONS = 15,
    RETRY_REFRESHES = 120,
    TIMEOUT_REFRESHES = 90
};
uint8_t link_role, link_status, pad2;
static uint8_t outgoing, timeout, handshake_delay;
static void listen(uint8_t b) {
    SB_REG = b;
    SC_REG = SIOF_XFER_START | SIOF_CLOCK_EXT;
}
static uint8_t send(uint8_t b) {
    SB_REG = b;
    SC_REG = SIOF_XFER_START | SIOF_CLOCK_INT;
    while (SC_REG & SIOF_XFER_START) {
    }
    return SB_REG;
}
void link_stop(void) {
    SC_REG = 0;
    link_status = OFFLINE;
    link_role = NO_LINK;
}
void link_begin(uint8_t role) {
    link_role = role;
    link_status = OFFER;
    outgoing = INPUT_HEADER;
    timeout = 0;
    handshake_delay = 5;
    SC_REG = 0;
    if (role == CLOCK_PEER) {
        listen(PEER_HELLO);
    }
}
static uint8_t offer(void) {
    if (link_role == CLOCK_OWNER) {
        if (handshake_delay) {
            --handshake_delay;
            return WAITING;
        }
        handshake_delay = 4;
        if (link_status == OFFER) {
            uint8_t frame = OFFER_HEADER |
                            (hz == 20   ? 0
                             : hz == 25 ? 4
                                        : 8) |
                            (goal == 0    ? 0
                             : goal == 5  ? 1
                             : goal == 10 ? 2
                                          : 3);
            if (send(frame) == PEER_HELLO) {
                link_status = CONFIRM;
            }
            return WAITING;
        }
        if (send(START_PAIR) != PEER_ACK) {
            link_status = OFFER;
            return WAITING;
        }
    } else {
        if (SC_REG & SIOF_XFER_START) {
            if (++timeout == RETRY_REFRESHES) {
                listen(link_status == OFFER ? PEER_HELLO : PEER_ACK);
                timeout = 0;
            }
            return WAITING;
        }
        timeout = 0;
        uint8_t b = SB_REG;
        if ((b & 0xf0) == OFFER_HEADER && (b & 12) != 12) {
            hz = 20 + 5 * ((b >> 2) & 3);
            goal = 5 * (b & 3);
            link_status = CONFIRM;
            listen(PEER_ACK);
            return WAITING;
        }
        if (link_status != CONFIRM || b != START_PAIR) {
            link_status = OFFER;
            listen(PEER_HELLO);
            return WAITING;
        }
        listen(outgoing);
    }
    link_status = CONNECTED;
    timeout = 0;
    pending = 0;
    return LINK_READY;
}

static uint8_t unpack(uint8_t b) {
    uint8_t v = b & DIRECTIONS;
    if (b & HIT_BIT) {
        v |= J_B;
    }
    if (b & START_BIT) {
        v |= J_START;
    }
    return v;
}
/* An open line usually reads $ff. The 01 prefix prevents it from looking like a valid
 * command. Only valid packets reset the disconnect timeout. */
uint8_t exchange(uint8_t due) {
    uint8_t received;
    if (link_status < CONNECTED) {
        return offer();
    }
    if (link_status > CONNECTED) {
        return WAITING;
    }
    if (++timeout >= TIMEOUT_REFRESHES) {
        link_status = DISCONNECTED;
        SC_REG = 0;
        return LINK_LOST;
    }
    if (link_role == CLOCK_OWNER) {
        if (!due) {
            return WAITING;
        }
        received = send(outgoing);
    } else {
        if (SC_REG & SIOF_XFER_START) {
            return WAITING;
        }
        received = SB_REG;
    }
    if ((received & INPUT_MASK) != INPUT_HEADER) {
        if (link_role == CLOCK_PEER) {
            listen(outgoing);
        }
        return WAITING;
    }
    timeout = 0;
    pad = unpack(link_role == CLOCK_OWNER ? outgoing : received);
    pad2 = unpack(link_role == CLOCK_OWNER ? received : outgoing);
    outgoing = INPUT_HEADER | (held & DIRECTIONS);
    if ((held | pending) & (J_UP | J_A)) {
        outgoing |= J_UP;
    }
    if (pending & J_B) {
        outgoing |= HIT_BIT;
    }
    if (pending & J_START) {
        outgoing |= START_BIT;
    }
    pending = 0;
    if (link_role == CLOCK_PEER) {
        listen(outgoing);
    }
    return INPUT_PAIR;
}
