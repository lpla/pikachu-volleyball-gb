/* Portable model of the table reader in predict.s, linked only into host tests.
 * Read the actual cartridge data without host alignment or byte-order assumptions.
 * The JavaScript oracle does not use these tables. See tools/flight.mjs for the layouts. */
#include "physics.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t flight_rom[65536], shot_rom[524288];

static void load(const char *path, uint8_t *data, size_t size) {
    FILE *f = fopen(path, "rb");
    if (!f || fread(data, 1, size, f) != size || fgetc(f) != EOF) {
        fprintf(stderr, "Missing or malformed table %s\n", path);
        exit(1);
    }
    fclose(f);
}

void load_tables(void) {
    load("build/flight.bin", flight_rom, sizeof flight_rom);
    load("build/shots.bin", shot_rom, sizeof shot_rom);
}

enum { BANK_SIZE = 16384, SPEEDS_PER_BANK = 20, SAMPLES_PER_PATH = 64 };

static uint16_t read_pair(const uint8_t *path, unsigned index) {
    assert(index < SAMPLES_PER_PATH);
    return path[index * 2] | ((uint16_t)path[index * 2 + 1] << 8);
}

typedef struct {
    unsigned time;
    int y, vy;
} Flight;

/* A steep rising shot always crosses the ceiling. At speed 25 the
 * uninterrupted rise would already be 325, greater than BALL_FLOOR.
 * During the rise the smash rule cannot reverse an upward velocity.
 * The crossing itself sets vy=1 before moving and gravity adds one. */
static void rise_to_ceiling(Flight *p) {
    assert(p->vy < -24);
    while (p->y + p->vy >= 0) {
        p->y += p->vy;
        ++p->vy;
        ++p->time;
    }
    assert(p->y <= NET_TOP);
    ++p->y;
    ++p->time;
    p->vy = 2;
}

static void follow_flight(Flight *p) {
    assert(p->vy >= -80 && p->vy <= 78 && p->vy % 2 == 0);
    unsigned velocity = (p->vy + 80) / 2;
    unsigned page = velocity % SPEEDS_PER_BANK;
    const uint8_t *start =
        flight_rom + (velocity / SPEEDS_PER_BANK) * BANK_SIZE + (page * 256 + p->y) * 3;
    p->time += start[0];
    p->y = start[1];
    p->vy = start[2];
}

int16_t fast_shot(int8_t vx, int16_t vy) {
    if (vy < -NET_TOP || vy > NET_TOP || vy % 2) {
        return -1;
    }
    /* Each path stores X before moving. Bit 9 indicates leftward travel.
     * The net never changes horizontal velocity in the smash forecast. */
    unsigned fast = (vx == 20 || vx == -20);
    const uint8_t *path = shot_rom + (24 + fast * 4) * BANK_SIZE + ball.x * 128;
    Flight p = {0, ball.y, vy};
    if (p.vy < -80) {
        rise_to_ceiling(&p);
    }
    /* A steep downward shot starts the scan immediately. The first
     * few positions can still be above the net. */
    if (p.vy <= 78) {
        follow_flight(&p);
        if (p.y == 255) {
            return read_pair(path, p.time - 1) & 511;
        }
    }
    for (;;) {
        uint16_t sample = read_pair(path, p.time);
        int x = sample & 511;
        if (x >= NET_LEFT && x <= NET_RIGHT && p.y > NET_TOP) {
            if (p.vy > 24) {
                /* Re-enter the same flight table after the ceiling.
                 * Keep time relative to the original X path. */
                p.vy = -p.vy;
                rise_to_ceiling(&p);
                follow_flight(&p);
                assert(p.y != 255 && p.vy <= 24);
                continue;
            }
            unsigned group = fast * 2 + ((sample >> 9) & 1);
            unsigned offset =
                (p.vy - 1) * BANK_SIZE + group * 4096 + (x - NET_LEFT) * 80 + p.y - (NET_TOP + 1);
            /* The signed byte stores displacement in units of ten. Both possible speeds
             * are multiples of ten, so this is exact. */
            return x + (int8_t)shot_rom[offset] * 10;
        }
        if (p.y + p.vy > BALL_FLOOR) {
            return x;
        }
        p.y += p.vy;
        ++p.vy;
        ++p.time;
    }
}
