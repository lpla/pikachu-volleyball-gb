/* Check the actual SM83 lookup separately from the portable model in shots.c.
 * Inject arguments at the function boundary with no LCD, interrupts or game
 * loop. Only the button-driven tests in sameboy.c can measure a whole frame. */
#include <sameboy/gb.h>
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "physics.h"

enum { STACK = 0xdffa, RETURN_PC = 0x3fff, ATLAS_BANK = 1 };
static GB_gameboy_t *gb;
static uint16_t entry, position, shadow;
static unsigned calls, fallbacks, longest;

/* Turning off the LCD still renders a blank screen. */
static uint32_t pixels[160 * 144];
static uint32_t color(GB_gameboy_t *device, uint8_t r, uint8_t g, uint8_t b) {
    (void)device;
    return r | (g << 8) | (b << 16);
}

static uint16_t address(const char *symbol) {
    FILE *map = fopen("build/base.noi", "r");
    assert(map);
    unsigned value;
    char line[256], name[128];
    while (fgets(line, sizeof line, map)) {
        if (sscanf(line, "DEF %127s %x", name, &value) == 2 && !strcmp(name, symbol)) {
            fclose(map);
            return value;
        }
    }
    fprintf(stderr, "Missing symbol %s\n", symbol);
    exit(1);
}

static void check(int x, int y, int vy) {
    /* Write the bytes used by predict.s. A host Ball can have padding. */
    ball.x = x;
    ball.y = y;
    GB_write_memory(gb, position, x);
    GB_write_memory(gb, position + 1, x >> 8);
    GB_write_memory(gb, position + 13, y);
    for (int speed = 10; speed <= 20; speed += 10) {
        int vx = x < NET_X ? speed : -speed;
        int expected = abs(vy) > NET_TOP ? -1 : predict(vx, vy, 1);
        GB_registers_t *r = GB_get_registers(gb);
        r->pc = entry;
        r->sp = STACK;
        r->af = (uint8_t)vx << 8;
        r->de = vy;
        r->bc = 0x5ca7;
        r->hl = 0x399a;
        /* Stop before fetching the sentinel instruction. A watchdog catches
         * a missing RET without treating a timing improvement as an error. */
        unsigned cycles = 0;
        while (r->pc != RETURN_PC && cycles < 70224) {
            cycles += GB_run(gb) / 2;
        }
        uint16_t bank;
        GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, &bank);
        if (r->pc != RETURN_PC || r->sp != STACK + 2 || (int16_t)r->bc != expected ||
            bank != ATLAS_BANK || GB_read_memory(gb, shadow) != bank) {
            fprintf(stderr, "(%d,%d) velocity (%d,%d) expected %d got %d PC=%04x SP=%04x bank=%u\n",
                    x, y, vx, vy, expected, (int16_t)r->bc, r->pc, r->sp, bank);
            exit(1);
        }
        ++calls;
        fallbacks += expected < 0;
        if (cycles > longest) {
            longest = cycles;
        }
    }
}

/* Fixed stream independent of the game's own random draws. */
static unsigned sample(unsigned range) {
    static uint32_t seed = 1234;
    seed = 1664525u * seed + 1013904223u;
    return (seed >> 8) % range;
}

int main(void) {
    entry = address("_fast_shot");
    position = address("_ball");
    shadow = address("__current_bank");
    gb = GB_init(GB_alloc(), GB_MODEL_DMG_B);
    GB_set_turbo_mode(gb, true, true);
    GB_set_pixels_output(gb, pixels);
    GB_set_rgb_encode_callback(gb, color);
    if (GB_load_rom(gb, "build/PikaVolley.gb")) {
        return 1;
    }
    GB_write_memory(gb, 0xff50, 1); /* Skip boot ROM. */
    GB_write_memory(gb, 0xffff, 0); /* IE */
    GB_write_memory(gb, 0xff40, 0); /* LCDC */
    GB_write_memory(gb, shadow, ATLAS_BANK);
    GB_write_memory(gb, STACK, RETURN_PC & 255);
    GB_write_memory(gb, STACK + 1, RETURN_PC >> 8);

    /* Walls, bank boundaries, both faces of the net and observed rallies.
     * Include the first even velocity outside the fast range on each side. */
    const int edges[] = {20,  21,  127, 128, 191, 192, 193, 204, 215, 216, 217,
                         222, 239, 240, 241, 255, 256, 383, 384, 431, 432};
    const int heights[] = {0,   1,   62,  64,  74,  79,  80,  81,  91,  114, 122, 147,
                           148, 175, 176, 177, 191, 192, 193, 212, 246, 247, 251, 252};
    for (int vy = -NET_TOP - 2; vy <= NET_TOP + 2; vy += 2) {
        for (size_t j = 0; j < sizeof heights / sizeof heights[0]; ++j) {
            for (size_t i = 0; i < sizeof edges / sizeof edges[0]; ++i) {
                check(edges[i], heights[j], vy);
            }
        }
    }
    for (unsigned i = 0; i < 30000; ++i) {
        int x = BALL_RADIUS + sample(COURT_WIDTH - BALL_RADIUS + 1);
        int y = sample(BALL_FLOOR + 1);
        int vy = 2 * (int)sample(NET_TOP + 1) - NET_TOP;
        check(x, y, vy);
    }
    printf("OK | %u SM83 forecasts, %u expected fallbacks, max %u T-cycles in isolation\n", calls,
           fallbacks, longest);
    GB_free(gb);
    GB_dealloc(gb);
}
