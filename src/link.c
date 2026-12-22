#include <gb/gb.h>
#include "link.h"
#include "game.h"
#include "modes.h"

/* Each peer shifts one byte out as it shifts another in. At 8192 bits/s this takes 4096
 * T-cycles. P1 uses the internal clock and can finish even with no cable. P2 polls while
 * connecting, then uses the serial interrupt to receive commands during play.
 *
 *   P1                   P2       Meaning
 *   100r rmme    <-->    3a       Single game, speed rr, music mm, effects e
 *   101r rmme    <-->    3a       First of two legs
 *   110r rmme    <-->    3a       Return leg
 *   33           <-->    36       Acknowledge and start
 *   01sb dddd    <-->    01sb dddd    Start, smash, four directions
 *
 * Both sides simulate the pair just exchanged. The newly sampled command goes into the
 * NEXT byte. One tick of latency lets the LCDs start out of phase. */
enum {
    OFFER_MASK = 0xe0,
    SINGLE_HEADER = 0x80,
    FIRST_HEADER = 0xa0,
    RETURN_HEADER = 0xc0,
    PEER_HELLO = 0x3a,
    START_PAIR = 0x33,
    PEER_ACK = 0x36,
    INPUT_HEADER = 0x40,
    INPUT_MASK = 0xc0,
    HIT_BIT = 16,
    START_BIT = 32,
    DIRECTIONS = 15,
    RETRY_REFRESHES = 120,
    TIMEOUT_REFRESHES = 90
};
uint8_t link_role, link_status, pad2;
static uint8_t timeout, handshake_delay;
static volatile uint8_t outgoing;

/* At 30 Hz, two ticks occasionally fall on consecutive LCD refreshes.
 * If P2 polls just before the last bit arrives, waiting for another
 * VBlank to arm SB can lose the start of the next byte. Arm it here.
 * The two-slot queue keeps both halves of each exchange together even
 * when a second transfer finishes before the game consumes the first.
 * The interrupt publishes pairs and the main loop consumes them. */
typedef struct {
    uint8_t sent, received;
} Commands;

static volatile Commands inbox[2];
static volatile uint8_t produced, consumed, overrun, peer_next;

void serial_isr(void) __critical __interrupt {
    uint8_t incoming = SB_REG;
    if ((incoming & INPUT_MASK) == INPUT_HEADER) {
        if ((uint8_t)(produced - consumed) == 2) {
            /* Stop the session rather than continue from different inputs. */
            overrun = 1;
            return;
        }
        volatile Commands *pair = &inbox[produced & 1];
        pair->received = incoming;
        pair->sent = outgoing;
        ++produced;
        outgoing = peer_next;
        /* Never repeat a smash or pause if no buttons were sampled
         * between two transfers. Keep horizontal movement continuous. */
        peer_next &= ~(HIT_BIT | START_BIT | J_UP);
    }
    SB_REG = outgoing;
    SC_REG = SIOF_XFER_START | SIOF_CLOCK_EXT;
}

static void stop_transfer(void) {
    IE_REG &= ~SIO_IFLAG;
    SC_REG = 0;
}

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
    stop_transfer();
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
            uint8_t header = leg ? RETURN_HEADER : paired ? FIRST_HEADER : SINGLE_HEADER;
            uint8_t speed = hz == 20 ? 0 : hz == 25 ? 1 : 2;
            uint8_t frame = header | (speed << 3) | (audio << 1) | effects;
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
        /* A fresh match cannot join a return leg. Otherwise both
         * players could think they own the same half of the court. */
        uint8_t header = b & OFFER_MASK;
        uint8_t speed = (b >> 3) & 3;
        uint8_t song = (b >> 1) & 3;
        uint8_t valid =
            leg ? header == RETURN_HEADER : header == SINGLE_HEADER || header == FIRST_HEADER;
        if (valid && speed < 3 && song < MUSIC_COUNT) {
            hz = 20 + 5 * speed;
            audio = song;
            effects = b & 1;
            paired = header != SINGLE_HEADER;
            link_status = CONFIRM;
            listen(PEER_ACK);
            return WAITING;
        }
        if (link_status != CONFIRM || b != START_PAIR) {
            link_status = OFFER;
            listen(PEER_HELLO);
            return WAITING;
        }
        consumed = produced = overrun = 0;
        peer_next = INPUT_HEADER;
        /* The final handshake byte also requested a serial interrupt.
         * Clear it before enabling the handler for gameplay. */
        IF_REG &= ~SIO_IFLAG;
        IE_REG |= SIO_IFLAG;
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
static uint8_t pack(void) {
    uint8_t command = INPUT_HEADER | (held & DIRECTIONS);
    if ((held | pending) & (J_UP | J_A)) {
        command |= J_UP;
    }
    if (pending & J_B) {
        command |= HIT_BIT;
    }
    if (pending & J_START) {
        command |= START_BIT;
    }
    pending = 0;
    return command;
}

/* An open line usually reads $ff. Only valid packets reset the timeout. */
uint8_t exchange(uint8_t due) {
    uint8_t sent, received;
    if (link_status < CONNECTED) {
        return offer();
    }
    if (link_status > CONNECTED) {
        return WAITING;
    }
    if (++timeout >= TIMEOUT_REFRESHES || (link_role == CLOCK_PEER && overrun)) {
        link_status = DISCONNECTED;
        stop_transfer();
        return LINK_LOST;
    }
    if (link_role == CLOCK_OWNER) {
        if (!due) {
            return WAITING;
        }
        sent = outgoing;
        received = send(sent);
        if ((received & INPUT_MASK) != INPUT_HEADER) {
            return WAITING;
        }
        outgoing = pack();
    } else {
        /* Publish the latest direction but latch short presses until
         * the serial interrupt picks up the next command. */
        uint8_t command = pack();
        __critical {
            peer_next = command | (peer_next & (START_BIT | HIT_BIT | J_UP));
        }
        if (consumed == produced) {
            return WAITING;
        }
        const volatile Commands *pair = &inbox[consumed & 1];
        sent = pair->sent;
        received = pair->received;
        ++consumed;
    }
    timeout = 0;
    /* P1 still supplies the clock when playing from the right. */
    pad = unpack(human_right ? received : sent);
    pad2 = unpack(human_right ? sent : received);
    return INPUT_PAIR;
}
