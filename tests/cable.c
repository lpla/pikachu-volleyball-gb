/* Two independent emulator cores. The consoles exchange serial bits only. They share
 * neither cartridge state nor frame boundaries. */
#include <sameboy/gb.h>
#include "cartridge.h"
#include "link.h"
#include "keys.h"
#include <string.h>
#include <stdlib.h>
#include <assert.h>

typedef struct {
    GB_gameboy_t *gb;
    uint64_t time;
    unsigned frames, match, ticks, pause, connected;
    unsigned winning_tick, returned_after;
    Cartridge view;
    uint32_t pixels[160 * 144];
    bool vbl, ready, active, skip;
    FILE *out;
} Unit;
static Unit unit[2];
static bool line, unplug, test_finish;
static unsigned bits, split;
#define R(k) (*u->view.k)
#define R16(k) word_at(u->view.k)
static uint32_t rgb(GB_gameboy_t *g, uint8_t r, uint8_t v, uint8_t b) {
    (void)g;
    return r | (v << 8) | (b << 16);
}
/* Latch P1's outgoing bit on the first edge. On the other edge, P2 returns its bit and
 * receives P1's. An open cable reads high. */
static void start(GB_gameboy_t *gb, bool b) {
    (void)gb;
    line = b;
}
static bool done(GB_gameboy_t *gb) {
    (void)gb;
    ++bits;
    if (unplug) {
        return true;
    }
    bool ret = GB_serial_get_data_bit(unit[1].gb);
    GB_serial_set_data_bit(unit[1].gb, line);
    return ret;
}
static void blank(GB_gameboy_t *gb, GB_vblank_type_t type) {
    if (type != GB_VBLANK_TYPE_NORMAL_FRAME) {
        return;
    }
    Unit *u = unit + (gb == unit[1].gb);
    if (u->skip) {
        u->vbl = true;
    }
    if (u->ready) {
        u->frames++;
        u->vbl = true;
        if (u->active) {
            u->match++;
            if (R(paused)) {
                u->pause++;
            }
            if (R(link_status) == CONNECTED) {
                u->connected++;
            }
        }
    }
}
static bool mark(GB_gameboy_t *gb, uint16_t addr, uint8_t val) {
    if (addr != PROBE_ADDRESS) {
        return true;
    }
    Unit *u = unit + (gb == unit[1].gb);
    switch (val) {
    case STUDIO_VISIBLE:
        if (u->winning_tick) {
            u->returned_after = u->ticks - u->winning_tick;
            u->ready = false;
            u->active = false;
            break;
        }
        u->skip = true;
        break;
    case TITLE_FADING:
        u->ready = false;
        break;
    case OPTIONS_VISIBLE:
        u->skip = false;
        u->ready = true;
        u->active = false;
        break;
    case COURT_VISIBLE:
        u->ready = true;
        u->active = true;
        fprintf(u->out, "N 0 %d\n", R16(match_seed));
        break;
    case NEXT_SERVE:
        fprintf(u->out, "S %u\n", R(server));
        break;
    case MATCH_WON:
        u->winning_tick = u->ticks;
        fprintf(u->out, "W %u\n", R(server));
        break;
    case STEP_END: {
        ++u->ticks;
        record_step(u->out, &u->view, read_input(u->view.in1), read_input(u->view.in2));
        break;
    }
    }
    return true;
}
static unsigned keys(Unit *u, int side) {
    if (u->skip) {
        /* P1 keeps English. P2 selects Japanese at the studio screen.
         * The language must never become part of the serial protocol. */
        if (side && R(language) == 0) {
            return KEY_RIGHT;
        }
        return KEY_SELECT;
    }
    unsigned n = u->active ? u->match : u->frames;
    if (!u->active) {
        if (n == 6 || n == 13 || (side && n == 20)) {
            return KEY_RIGHT;
        }
        if (!side && (n == 27 || n == 41)) {
            return KEY_DOWN;
        }
        if (!side && n == 34) {
            return KEY_RIGHT;
        }
        if (!side && (n == 48 || (test_finish && n == 55))) {
            return KEY_LEFT;
        }
        return n == (side ? 30 : 62) ? KEY_START : 0;
    }
    if (test_finish) {
        /* Both players move to the net so the serves land untouched. P2, the external
         * clock peer, is the only one to press B after the last point. Both systems must
         * return well before the automatic exit. */
        if (u->winning_tick && u->ticks - u->winning_tick >= 75) {
            return side ? KEY_B : 0;
        }
        return side ? KEY_LEFT : KEY_RIGHT;
    }
    if (n == (side ? 940 : 860)) {
        return KEY_START;
    }
    if (n < 240) {
        return 0;
    }
    return (n % (side ? 147 : 113) < 63 ? KEY_RIGHT : KEY_LEFT) |
           ((n % (side ? 83 : 91)) < 8 ? KEY_A : 0) | ((n % (side ? 27 : 33)) == 5 ? KEY_B : 0);
}
int main(int argc, char **argv) {
    test_finish = argc == 10 && !strcmp(argv[9], "--finish");
    if (argc != 9 && !test_finish) {
        fprintf(stderr,
                "cable ROM NOI BOOT1 BOOT2 dmg|cgb dmg|cgb frame_limit prefix [--finish]\n");
        return 2;
    }
    char path[512];
    unsigned limit = atoi(argv[7]);
    for (int i = 0; i < 2; i++) {
        Unit *u = &unit[i];
        GB_gameboy_t *g = u->gb =
            GB_init(GB_alloc(), !strcmp(argv[5 + i], "cgb") ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
        GB_set_turbo_mode(g, true, true);
        GB_set_emulate_joypad_bouncing(g, false);
        GB_set_pixels_output(g, u->pixels);
        GB_set_rgb_encode_callback(g, rgb);
        GB_set_vblank_callback(g, blank);
        GB_set_write_memory_callback(g, mark);
        if (GB_load_boot_rom(g, argv[3 + i]) || GB_load_rom(g, argv[1])) {
            return 3;
        }
        u->view =
            inspect_cartridge(argv[2], GB_get_direct_access(g, GB_DIRECT_ACCESS_RAM, NULL, NULL));
        snprintf(path, sizeof path, "%s%d.trace", argv[8], i + 1);
        u->out = fopen(path, "w");
        assert(u->out);
    }
    GB_set_serial_transfer_bit_start_callback(unit[0].gb, start);
    GB_set_serial_transfer_bit_end_callback(unit[0].gb, done);
    /* Run whichever system has accumulated fewer cycles. Forcing the LCDs into lockstep
     * here would hide bugs caused by phase differences. */
    while (unit[0].time < ((uint64_t)(limit + 1200) * 140448)) {
        int side = unit[0].time > unit[1].time;
        Unit *u = &unit[side];
        u->time += GB_run(u->gb);
        /* STUDIO_VISIBLE ends VBlank counting. Check here so the observer cannot drift
         * into another automatic match. */
        if (test_finish && unit[0].returned_after && unit[1].returned_after) {
            break;
        }
        if (u->vbl) {
            u->vbl = false;
            GB_set_key_mask(u->gb, keys(u, side));
            if (test_finish) {
                continue;
            }
            if (!unplug && unit[0].connected >= limit && unit[0].ticks == unit[1].ticks) {
                unplug = true;
                split = unit[0].frames;
            }
            if (unplug && unit[0].frames > split + 110) {
                break;
            }
        }
    }
    int ok = unit[0].ticks == unit[1].ticks && unit[0].ticks > 100;
    for (int i = 0; i < 2; i++) {
        Unit *u = &unit[i];
        assert(R(language) == i);
        printf("P%d %s linked=%u ticks=%u paused_frames=%u hz=%d goal=%d bits=%u timeout=%d\n",
               i + 1, argv[5 + i], u->connected, u->ticks, u->pause, R(hz), R(goal), bits,
               R(link_status) == DISCONNECTED);
        if (test_finish) {
            printf("P%d returned_after=%u\n", i + 1, u->returned_after);
            if (u->returned_after < 75 || u->returned_after > 80 || R(goal) != 5) {
                ok = 0;
            }
        } else if (!u->pause || R(link_status) != DISCONNECTED || R(hz) != 30 || R(goal) != 10) {
            ok = 0;
        }
        fclose(u->out);
        GB_free(u->gb);
        GB_dealloc(u->gb);
    }
    return ok ? 0 : 1;
}
