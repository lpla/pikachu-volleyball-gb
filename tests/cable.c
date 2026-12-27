/* Two independent emulator cores. The consoles exchange serial bits only. They share
 * neither cartridge state nor frame boundaries. */
#include <sameboy/gb.h>
#include "game.h"
#include "modes.h"
#define EXTRA_WATCHED(X)                                                                           \
    X(paired) X(leg) X(human_right) X(human_total) X(opponent_total) X(mode_page)
#include "cartridge.h"
#include "link.h"
#include "keys.h"
#include "opening.h"
#include "font.inc"
#include <string.h>
#include <stdlib.h>
#include <assert.h>

typedef struct {
    GB_gameboy_t *gb;
    uint64_t time, last_vblank, begin;
    unsigned peak;
    unsigned frames, match, ticks, pause, connected;
    unsigned winning_tick, returned_after, results, result_frame;
    Cartridge view;
    uint32_t pixels[160 * 144];
    bool vbl, ready, active, skip;
    FILE *out;
} Unit;
static Unit unit[2];
static bool line, unplug, test_finish, two_legs, host_effects;
static unsigned host_music;
static bool unplug_paused, unplug_on_serve, mixed;
static unsigned served;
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
    /* A missed first bit can still yield a byte with a valid header.
     * Check the receiver itself, including consecutive 30 Hz ticks. */
    if (*unit[0].view.link_status == CONNECTED) {
        assert(GB_safe_read_memory(unit[1].gb, 0xff02) & 0x80);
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
    u->last_vblank = u->time;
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
    case SCREEN_LOADING:
        u->begin = 0;
        break;
    case FRAME_BEGIN:
        if (u->active && R(screen) == MATCH) {
            u->begin = u->last_vblank;
        }
        break;
    case FRAME_END:
        if (u->begin) {
            unsigned elapsed = (u->time - u->begin) / 2;
            if (elapsed > u->peak) {
                u->peak = elapsed;
            }
            assert(u->last_vblank == u->begin && elapsed < 70224);
            u->begin = 0;
        }
        break;
    case STUDIO_VISIBLE:
        u->skip = true;
        break;
    case TITLE_INTERACTIVE:
        if (u->skip) {
            u->skip = false;
            u->ready = true;
        } else if (u->winning_tick) {
            u->returned_after = u->ticks - u->winning_tick;
            u->ready = false;
            u->active = false;
        }
        break;
    case TITLE_FADING:
        u->ready = false;
        break;
    case OPTIONS_VISIBLE:
        u->skip = false;
        u->ready = true;
        u->active = false;
        break;
    case MODES_VISIBLE:
        if (two_legs) {
            assert(R(paired) && R(leg) == u->results);
            assert(R(human_right) == ((gb == unit[1].gb) ^ R(leg)));
            assert(R(mode_page) == (u->results ? COMPLETE : SWITCH_SIDES));
            if (u->results) {
                assert(R(human_total) == 29 && R(opponent_total) == 29);
            } else {
                assert(R(human_total) == (gb == unit[1].gb ? 15 : 14));
            }
            u->result_frame = u->frames;
            u->results++;
            u->active = false;
        }
        break;
    case COURT_VISIBLE:
        u->ready = true;
        u->active = true;
        fprintf(u->out, "N 0 %d\n", R16(match_seed));
        break;
    case NEXT_SERVE:
        ++served;
        fprintf(u->out, "S %u\n", R(server));
        break;
    case MATCH_WON:
        u->winning_tick = u->ticks;
        fprintf(u->out, "W %u\n", R(server));
        break;
    case STEP_END: {
        assert(R(hz) == 30 && R(goal) == 15 && R(paired) == two_legs);
        assert(R(audio) == host_music && R(effects) == host_effects);
        ++u->ticks;
        record_step(u->out, &u->view, read_input(u->view.in1), read_input(u->view.in2));
        break;
    }
    }
    return true;
}
static unsigned keys(Unit *u, int side) {
    if (u->skip) {
        return KEY_START;
    }
    unsigned n = u->active ? u->match : u->frames;
    if (!u->active && u->results) {
        /* Confirm at different times to exercise the second handshake. */
        return n - u->result_frame == (side ? 25 : 8) ? KEY_A : 0;
    }
    if (!u->active) {
        /* Visit Options first. P2 changes only language and keeps
         * local defaults until the host sends the match settings. */
        if (n == 6) {
            return KEY_UP;
        }
        if (n == 13) {
            return KEY_A;
        }
        if (side) {
            if (n == 20) {
                return KEY_UP;
            }
            if (n == 27) {
                return KEY_RIGHT;
            }
            if (n == 34) {
                return KEY_B;
            }
            if (n == 41 || n == 48 || n == 62) {
                return KEY_DOWN;
            }
            if (n == 55) {
                return KEY_A;
            }
            if (n == 69) {
                assert(R(screen) == PICK_ROLE && R(cursor) == 1 && R(language) == 1);
                assert(R(hz) == 25 && R(audio) == PCM_AUDIO && R(effects));
                return KEY_START;
            }
            return 0;
        }
        if (n == 27 || n == 41 || n == 55 || n == 76 || n == 83) {
            return KEY_DOWN;
        }
        if ((two_legs && n == 20) || n == 34 || (!host_effects && n == 62)) {
            return KEY_RIGHT;
        }
        if (n == 48 && host_music != PCM_AUDIO) {
            return host_music == GB_AUDIO ? KEY_RIGHT : KEY_LEFT;
        }
        if (n == 69) {
            return KEY_B;
        }
        if (n == 90) {
            return KEY_A;
        }
        return n == 97 ? KEY_START : 0;
    }
    if (test_finish) {
        /* Both players move to the net so the serves land untouched. P2, the external
         * clock peer, is the only one to press B after the last point. Both systems must
         * return well before the automatic exit. */
        /* Each serve lands untouched. The right side wins 15-14 both
         * times, so swapping sides must produce a 29-29 draw. */
        if (two_legs) {
            return (side ^ R(leg)) ? KEY_LEFT : KEY_RIGHT;
        }
        if (u->winning_tick && u->ticks - u->winning_tick >= 75) {
            return side ? KEY_B : 0;
        }
        return side ? KEY_LEFT : KEY_RIGHT;
    }
    if (unplug_on_serve) {
        return 0;
    }
    if (unplug_paused) {
        /* Let the two clocks drift. Request a pause exactly once on
         * the owner, then leave both controllers alone until timeout. */
        return !side && u->connected == 700 ? KEY_START : 0;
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
    unplug_on_serve = argc == 10 && !strcmp(argv[9], "--unplug-on-serve");
    unplug_paused = argc == 10 && !strcmp(argv[9], "--unplug-paused");
    /* An explicit second ROM and symbol map exercise compatibility
     * with the previous release. Never use one build's WRAM addresses
     * to inspect another. */
    mixed = argc == 12 && !strcmp(argv[9], "--peer");
    bool gb_legs = argc == 10 && !strcmp(argv[9], "--gb-legs");
    two_legs = gb_legs || (argc == 10 && !strcmp(argv[9], "--legs"));
    test_finish = two_legs || (argc == 10 && !strcmp(argv[9], "--finish"));
    host_music = gb_legs ? GB_AUDIO : two_legs ? PCM_AUDIO : test_finish ? MUSIC_OFF : GB_AUDIO;
    host_effects = two_legs;
    if (argc != 9 && !test_finish && !unplug_paused && !unplug_on_serve && !mixed) {
        fprintf(stderr,
                "cable ROM NOI BOOT1 BOOT2 dmg|cgb dmg|cgb frame_limit prefix "
                "[--finish|--legs|--gb-legs|--peer ROM NOI|--unplug-paused|--unplug-on-serve]\n");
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
        const int cart = mixed && i ? 10 : 1;
        if (GB_load_boot_rom(g, argv[3 + i]) || GB_load_rom(g, argv[cart])) {
            return 3;
        }
        u->view = inspect_cartridge(argv[cart + 1],
                                    GB_get_direct_access(g, GB_DIRECT_ACCESS_RAM, NULL, NULL));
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
        /* TITLE_INTERACTIVE ends VBlank counting. Check here so the observer cannot drift
         * into another automatic match. */
        if (two_legs && unit[0].results == 2 && unit[1].results == 2) {
            break;
        }
        if (test_finish && unit[0].returned_after && unit[1].returned_after) {
            break;
        }
        if (u->vbl) {
            u->vbl = false;
            GB_set_key_mask(u->gb, keys(u, side));
            if (test_finish) {
                continue;
            }
            /* Both ends have finished fading to black. Without another
             * exchange neither will reach the first fade-in tick. */
            bool drop = unplug_on_serve ? served == 2 : unit[0].connected >= limit;
            if (!unplug && drop && unit[0].ticks == unit[1].ticks) {
                if (unplug_paused) {
                    for (int player = 0; player < 2; player++) {
                        Unit *p = &unit[player];
                        const uint8_t *vram =
                            GB_get_direct_access(p->gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
                        assert(*p->view.paused && p->pause > 10);
                        assert(!memcmp(vram + 0x1000, pause_rows[player][1], 320));
                    }
                }
                unplug = true;
                split = unit[0].frames;
            }
            if (unplug && unit[0].frames > split + 110) {
                break;
            }
        }
    }
    int ok = unit[0].ticks == unit[1].ticks &&
             (unplug_on_serve ? served == 2 && unit[0].ticks > 0 : unit[0].ticks > 100);
    for (int i = 0; i < 2; i++) {
        Unit *u = &unit[i];
        assert(R(language) == i);
        /* After a single match P2 must regain its own preferences. */
        bool restored = i && u->returned_after;
        assert(R(audio) == (restored ? PCM_AUDIO : host_music));
        assert(R(effects) == (restored ? 1 : host_effects));
        printf(
            "P%d %s linked=%u ticks=%u paused_frames=%u hz=%d goal=%d bits=%u timeout=%d peak=%u\n",
            i + 1, argv[5 + i], u->connected, u->ticks, u->pause, R(hz), R(goal), bits,
            R(link_status) == DISCONNECTED, u->peak);
        if (two_legs) {
            printf("P%d legs=%u total=%u-%u\n", i + 1, u->results, R(human_total),
                   R(opponent_total));
            if (u->results != 2 || R(goal) != 15 || R(hz) != 30) {
                ok = 0;
            }
        } else if (test_finish) {
            printf("P%d returned_after=%u\n", i + 1, u->returned_after);
            if (u->returned_after < 75 || u->returned_after > 80 || R(goal) != 15 ||
                R(hz) != (i ? 25 : 30)) {
                ok = 0;
            }
        } else if (unplug_on_serve) {
            assert(served == 2 && !R(paused) && R(link_status) == DISCONNECTED);
            assert(R(score1) + R(score2) == 1 && R(wait_ticks) && R(hz) == 30 && R(goal) == 15);
        } else if (!u->pause || R(link_status) != DISCONNECTED || R(hz) != 30 || R(goal) != 15) {
            ok = 0;
        }
        if (unplug_paused || unplug_on_serve) {
            /* Check the actual pixels, the text map and the restored alphabet. */
            assert(footer_visible(u->pixels));
            const uint8_t *rom = GB_get_direct_access(u->gb, GB_DIRECT_ACCESS_ROM, NULL, NULL);
            const uint8_t *vram = GB_get_direct_access(u->gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
            const uint8_t *bank = rom + (LANGUAGE_BANK + i - 1) * 0x4000;
            assert(!memcmp(vram + 0x1000, bank + (uintptr_t)UI_ALPHABET, 25 * 16));
            assert(!memcmp(vram + 0x1800 + 17 * 32, bank + (uintptr_t)UI_MESSAGES + 4 * 20, 20));
        }
        fclose(u->out);
        GB_free(u->gb);
        GB_dealloc(u->gb);
    }
    return ok ? 0 : 1;
}
