/* Portable model of the table reader in predict.s, linked only into host-fast. Read the
 * actual cartridge data without host alignment or byte-order assumptions. The JavaScript
 * oracle does not use these tables. See tools/flight.mjs for the three record layouts. */
#include "physics.h"
#include <assert.h>

extern uint8_t flight_rom[65536], shot_rom[524288];

enum { BANK_SIZE = 16384, SPEEDS_PER_BANK = 20, SAMPLES_PER_PATH = 64 };

static uint16_t read_pair(const uint8_t *path, unsigned index) {
    assert(index < SAMPLES_PER_PATH);
    return path[index * 2] | ((uint16_t)path[index * 2 + 1] << 8);
}

int16_t fast_shot(int8_t vx, int16_t vy) {
    /* Each vertical page has 256 initial heights. There are 80 velocity indices since
     * every smash uses an even velocity. */
    if (vy < -80 || vy > 78 || vy % 2) {
        return -1;
    }
    unsigned velocity = (vy + 80) / 2;
    unsigned page = velocity % SPEEDS_PER_BANK;
    const uint8_t *start =
        flight_rom + (velocity / SPEEDS_PER_BANK) * BANK_SIZE + (page * 256 + ball.y) * 3;
    unsigned time = start[0], y = start[1], speed = start[2];

    /* The last eight banks store 64 pairs per starting X. Bit 9 indicates leftward travel. */
    unsigned fast = (vx == 20 || vx == -20);
    const uint8_t *path = shot_rom + (24 + fast * 4) * BANK_SIZE + ball.x * 128;
    if (y == 255) {
        return read_pair(path, time - 1) & 511;
    }
    for (;;) {
        uint16_t sample = read_pair(path, time++);
        int x = sample & 511;
        if (x >= NET_LEFT && x <= NET_RIGHT) {
            if (speed > 24) {
                return -1;
            }
            unsigned group = fast * 2 + ((sample >> 9) & 1);
            unsigned offset =
                (speed - 1) * BANK_SIZE + group * 4096 + (x - NET_LEFT) * 80 + y - (NET_TOP + 1);
            /* The signed byte stores displacement in units of ten. Both possible speeds
             * are multiples of ten, so this is exact. */
            return x + (int8_t)shot_rom[offset] * 10;
        }
        if (y + speed > BALL_FLOOR) {
            return x;
        }
        y += speed++;
    }
}
