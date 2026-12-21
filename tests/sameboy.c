/* Start from open boot ROMs and send only button presses. The markers in probe.h separate
 * LCD-off loading time from regular frames. GB_run counts 8 MHz units, so divide by two to
 * get T-cycles at normal speed. */
#include <sameboy/gb.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "cartridge.h"
#include "keys.h"
#include "art.h"
#include "opening.h"
#include "opening.inc"

static Cartridge ram;
#define R(k) (*ram.k)
#define R16(k) word_at(ram.k)
static FILE *trace, *stats, *vid, *snd;
static char prefix[512];
static uint32_t pixels[160 * 144];
static uint64_t counter, lastv, begin, phys, span, peak, misses, active, steps, timing, samples,
    loud, samples_match;
static unsigned late_scroll, scroll_writes, max_delay, queued_beach;
enum {
    LEFT_GAME,
    CPU_DEMO,
    RIGHT_PRACTICE,
    AUTO_DEMO,
    TITLE_SEQUENCE,
    MUSIC_TEST,
    LANGUAGE_TOUR,
    CPU_RALLY,
    SOLO_RALLY
};
static int menu_wait;
static unsigned target_language, checks;
static int skip, opening_stage, entrance[5], voice_count, impact_count, simultaneous;
static unsigned front_start, front_max, front_gaps, front_tasks;
static int in_frame, started, on_court, sequence, frame, local, line_max, oam_max, frame_end,
    capture, scored, matches, wins, paused_frames;
static int begin_id, step_id, diagnostics;
static void diag(GB_gameboy_t *gb, const char *s, GB_log_attributes_t a) {
    (void)gb;
    (void)a;
    if (diagnostics++ < 5) {
        fputs(s, stderr);
    }
    if (diagnostics > 300) {
        fprintf(stderr, "Too many emulator diagnostics\n");
        exit(4);
    }
}
static uint8_t *oam;
static unsigned stream_frames;
static uint32_t color(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b) {
    (void)gb;
    return r | (g << 8) | (b << 16) | 0xff000000u;
}
static void sample_cb(GB_gameboy_t *gb, GB_sample_t *s) {
    (void)gb;
    if (!started) {
        return;
    }
    ++samples;
    if (on_court) {
        samples_match++;
        if (abs(s->left) > 256) {
            ++loud;
        }
    }
    if (snd && (sequence == MUSIC_TEST || stream_frames < (unsigned)capture)) {
        fwrite(s, sizeof(*s), 1, snd);
    }
}
static void picture(const char *id) {
    char file[640];
    snprintf(file, sizeof file, "%s-%s.ppm", prefix, id);
    FILE *f = fopen(file, "wb");
    assert(f);
    fprintf(f, "P6\n160 144\n255\n");
    for (int i = 0; i < 160 * 144; i++) {
        fwrite(pixels + i, 1, 3, f);
    }
    fclose(f);
}
/* A Game Boy pointer addresses a 16 KiB window, not a byte offset in the
 * ROM file. The emulator exposes the whole ROM independently of MBC5. */
static const uint8_t *language_data(GB_gameboy_t *gb, const uint8_t *address) {
    const uint8_t *rom = GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, NULL);
    assert(R(language) < LANGUAGE_COUNT);
    return rom + (LANGUAGE_BANK + R(language)) * 0x4000 + ((uintptr_t)address - 0x4000);
}
/* Compare the live menu to the same maps compiled into the cartridge. A tile write
 * lost during LCD mode 3 can leave just one square blank even when animation timing and
 * controller input are correct. VRAM rows span 32 tiles. CGB attributes live in bank 1. */
static void check_selection(GB_gameboy_t *gb, int two_players) {
    const uint8_t *map = language_data(gb, two_players ? UI_PAIR : UI_MENU);
    const uint8_t *vram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
    for (unsigned row = 0; row < 4; ++row) {
        for (unsigned col = 0; col < 10; ++col) {
            unsigned x = 5 + col, y = 9 + row;
            unsigned src = two_players ? 10 * row + col : 20 * y + x;
            unsigned dst = 0x1800 + 32 * y + x;
            unsigned tile = map[src];
            unsigned attr = (two_players ? second_attr : front_attr)[src];
            if (vram[dst] != tile || (GB_is_cgb_in_cgb_mode(gb) && vram[dst + 0x2000] != attr)) {
                fprintf(stderr, "%dP selection mismatch at (%u,%u), tile %u expected %u\n",
                        1 + two_players, x, y, vram[dst], tile);
                exit(5);
            }
        }
    }
}

/* Inspect live VRAM after switching languages and again after returning
 * from the options screen. The test only sends buttons. It never writes
 * directly to the running game. */
static void check_language(GB_gameboy_t *gb) {
    const uint8_t *vram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
    if (frame == 8) {
        assert(R(language) == LANGUAGE_COUNT - 1);
    }
    if (frame == 16) {
        assert(!R(language));
    }
    if (frame == 46 || frame == 104) {
        assert(R(language) == target_language);
        check_selection(gb, 0);
        assert(!memcmp(vram + 0x800, language_data(gb, UI_COMMON), 128 * 16));
        picture(frame == 46 ? "front" : "back");
        ++checks;
    }
    if (frame == 62 || frame == 70 || frame == 78) {
        unsigned expected = (target_language + LANGUAGE_COUNT - (frame == 70)) % LANGUAGE_COUNT;
        assert(R(language) == expected && R(cursor) == 4);
        const uint8_t *choice = language_data(gb, UI_CHOICES);
        assert(!memcmp(vram + 0x1800 + 15 * 32 + 11, choice + 16 * 8, 8));
        assert(vram[0x1800 + 15 * 32 + 1] == choice[17 * 8]);
        picture(frame == 70 ? "previous" : "options");
        ++checks;
    }
    /* VRAM may look correct at VBlank even if the LCD saw half a
     * banner. After the fade this rectangle has a static background.
     * Each of the six sizes should change the picture exactly once. */
    if (on_court && local >= 41 && local <= 166) {
        static uint32_t previous[16][64];
        static unsigned changes;
        int changed = 0;
        for (unsigned y = 0; y < 16; ++y) {
            const uint32_t *row = pixels + (40 + y) * 160 + 48;
            changed |= memcmp(previous[y], row, sizeof previous[y]) != 0;
            memcpy(previous[y], row, sizeof previous[y]);
        }
        changes += local > 41 && changed;
        if (local == 166) {
            assert(changes == 6);
        }
    }
    if (on_court && local == 162) {
        assert(R(language) == target_language);
        assert(
            !memcmp(vram + 0x1000 + HUD * 16, language_data(gb, UI_ALPHABET), (BANNER - HUD) * 16));
        picture("banner");
        ++checks;
    }
    /* Check every size of the start banner. One missed store in LCD
     * mode 3 can leave a few stale pixels in an otherwise correct tile. */
    if (on_court && local < 170) {
        static const uint8_t at[] = {54, 47, 38, 28, 18, 8};
        static unsigned next;
        if (next < sizeof(at) && R(wait_ticks) == at[next]) {
            assert(!memcmp(vram + 0x1000 + BANNER * 16, language_data(gb, UI_BANNERS) + next * 256,
                           256));
            for (unsigned i = 0; i < 16; ++i) {
                unsigned offset = (5 + i / 8) * 32 + 6 + i % 8;
                assert(vram[0x1800 + offset] == BANNER + i);
            }
            ++next;
            ++checks;
        }
    }
    if (on_court && local == 230) {
        assert(R(paused));
        assert(!memcmp(vram + 0x1800 + 32 * 17, language_data(gb, UI_MESSAGES), 20));
        picture("paused");
        ++checks;
    }
}

/* VBlank runs before the next OAM DMA. The sprite list just displayed
 * must match the shadow table at the previous VBlank, including frames
 * where the game saved time by skipping the transfer. */
static void check_oam(void) {
    static uint8_t expected[160];
    if (local > 1) {
        assert(!memcmp(expected, oam, sizeof expected));
    }
    memcpy(expected, ram.shadow_OAM, sizeof expected);
}

/* Read back only bytes the cartridge has initialized. A write to a CGB
 * data port in mode 3 can advance the auto-increment index without ever
 * changing the color, so the final index alone tells us very little. */
static uint8_t palette[2][64], known[2][64];
static void check_colors(GB_gameboy_t *gb) {
    for (unsigned bank = 0; bank < 2; ++bank) {
        const uint8_t *actual = GB_get_direct_access(
            gb, bank ? GB_DIRECT_ACCESS_OBP : GB_DIRECT_ACCESS_BGP, NULL, NULL);
        for (unsigned i = 0; i < 64; ++i) {
            if (known[bank][i] && palette[bank][i] != actual[i]) {
                fprintf(stderr, "Frame %d palette %u byte %u expected %u got %u\n", frame, bank, i,
                        palette[bank][i], actual[i]);
                exit(5);
            }
        }
    }
}

static void vblank(GB_gameboy_t *gb, GB_vblank_type_t type) {
    if (type != GB_VBLANK_TYPE_NORMAL_FRAME) {
        return;
    }
    lastv = counter;
    if (skip) {
        frame_end = 1;
        return;
    }
    if (!started) {
        return;
    }
    ++frame;
    ++local;
    frame_end = 1;
    if (GB_is_cgb_in_cgb_mode(gb)) {
        check_colors(gb);
    }
    if (on_court) {
        check_oam();
    }
    if (sequence == LANGUAGE_TOUR) {
        check_language(gb);
    }
    /* Start on 1P, move down to 2P, then back up to 1P. */
    if (sequence == TITLE_SEQUENCE && opening_stage == 3 &&
        (local == 12 || local == 71 || local == 110)) {
        check_selection(gb, local == 71);
    }
    if (sequence == TITLE_SEQUENCE && !on_court && opening_stage && local == 12) {
        picture(opening_stage == 1   ? "mark"
                : opening_stage == 2 ? "burst"
                : opening_stage == 3 ? "main"
                                     : "fade");
    }
    if (sequence == TITLE_SEQUENCE && local == 95 && opening_stage == 1) {
        picture("studio");
    }
    if (sequence == TITLE_SEQUENCE && opening_stage == 2 && local == 98) {
        picture("slide");
    }
    if (sequence == TITLE_SEQUENCE && opening_stage == 3 && local == 71) {
        picture("link");
    }
    if (local == 4 && !on_court && !matches) {
        picture("title");
    }
    if (on_court) {
        if (R(paused)) {
            paused_frames++;
        }
        if (R(beach_pending) > queued_beach) {
            queued_beach = R(beach_pending);
        }
        if (matches == 1) {
            if (local == 13) {
                picture("start");
            }
            if (local == 182) {
                picture("serve");
            }
            if (local == 209) {
                picture("play");
            }
            if (local == 320) {
                picture("rally");
            }
            if (R(paused) && paused_frames == 3) {
                picture("pause");
            }
            if (R(ended) && R(wait_ticks) == 0 && R(score2) + R(score1) == R(goal) + 1 &&
                !(local % 110)) {
                picture("end");
            }
        }
        /* The LCD counts by Y even for sprites off screen in X. */
        int scan[144] = {0}, objects = 0;
        for (int i = 0; i < 40; i++) {
            int top = oam[i * 4] - 16;
            if (top >= 144 || top + 8 <= 0) {
                continue;
            }
            objects++;
            for (int j = top; j < top + 8; j++) {
                if (j >= 0 && j < 144) {
                    ++scan[j];
                    if (scan[j] > line_max) {
                        line_max = scan[j];
                    }
                }
            }
        }
        if (objects > oam_max) {
            oam_max = objects;
        }
    }
    if (vid && stream_frames < (unsigned)capture) {
        fwrite(pixels, sizeof pixels, 1, vid);
        stream_frames++;
    }
}
/* Reconstruct hardware input independently of decode(). Start CPU inputs at zero so the
 * oracle must make its own decisions. */
static void emit_trace(void) {
    unsigned pad = R(pad);
    Input buttons = {.x = pad & KEY_LEFT    ? -1
                          : pad & KEY_RIGHT ? 1
                                            : 0,
                     .y = pad & (KEY_A | KEY_UP) ? -1
                          : pad & KEY_DOWN       ? 1
                                                 : 0,
                     .hit = !!(pad & KEY_B)};
    Input none = {0};
    record_step(trace, &ram, R(cpu_mask) & CPU_LEFT ? none : buttons,
                R(cpu_mask) & CPU_RIGHT ? none : buttons);
}
static bool write_cb(GB_gameboy_t *gb, uint16_t addr, uint8_t v) {
    if ((addr == 0xff69 || addr == 0xff6b) && GB_is_cgb_in_cgb_mode(gb)) {
        unsigned bank = addr == 0xff6b;
        unsigned index = GB_safe_read_memory(gb, addr - 1) & 63;
        palette[bank][index] = v;
        known[bank][index] = 1;
        if ((GB_safe_read_memory(gb, 0xff40) & 0x80) &&
            (GB_safe_read_memory(gb, 0xff41) & 3) == 3) {
            fprintf(stderr, "Palette write during pixel transfer at frame %d\n", frame);
            exit(5);
        }
    }
    /* The same cloud tiles are reused lower down. Check each pixel
     * row against its first scanline, not just its last use. */
    const unsigned cloud = 0x9000 + PUFF * 16;
    if (on_court && addr >= cloud && addr < cloud + 96 &&
        (GB_safe_read_memory(gb, 0xff40) & 0x80)) {
        const unsigned offset = addr - cloud;
        const unsigned first = 16 + (offset / 48) * 8 + (offset % 16) / 2;
        const unsigned ly = GB_safe_read_memory(gb, 0xff44);
        if (ly < 144 && ly >= first) {
            fprintf(stderr, "Frame %d cloud byte %u at line %u, needed at %u\n", frame, offset, ly,
                    first);
            exit(5);
        }
    }
    if (addr == 0xff43 && on_court) {
        unsigned y = GB_safe_read_memory(gb, 0xff44);
        /* SCX changes belong in empty bands. Check the actual write rather than the time
         * at which STAT requested an interrupt. */
        if (y < 144) {
            unsigned base = y < 32 ? 16 : y < 56 ? 32 : y < 72 ? 56 : 72;
            if (y < 16 || (y >= 20 && y < 32) || (y >= 40 && y < 56) || (y >= 61 && y < 72) ||
                y >= 80) {
                late_scroll++;
            }
            if (y >= base && y - base > max_delay) {
                max_delay = y - base;
            }
            scroll_writes++;
        }
    }
    if (addr != PROBE_ADDRESS) {
        return true;
    }
    switch (v) {
    case STUDIO_VISIBLE:
        if (sequence == TITLE_SEQUENCE) {
            /* The shortcut restarts the studio scene. Time the entire
             * animation from the first frame in the chosen language. */
            skip = R(language) != target_language;
            if (skip) {
                break;
            }
            started = 1;
            local = 0;
            opening_stage = 1;
        } else {
            skip = 1;
        }
        break;
    case TITLE_ANIMATING:
        if (sequence == TITLE_SEQUENCE) {
            local = 0;
            opening_stage = 2;
            entrance[1] = frame;
        }
        break;
    case TITLE_INTERACTIVE:
        if (sequence == LANGUAGE_TOUR) {
            skip = 0;
            started = 1;
            local = 0;
        }
        if (sequence == TITLE_SEQUENCE) {
            local = 0;
            opening_stage = 3;
            entrance[2] = frame;
        }
        break;
    case TITLE_FADING:
        if (sequence == TITLE_SEQUENCE) {
            local = 0;
            opening_stage = 4;
            entrance[3] = frame;
        } else {
            started = 0;
        }
        break;
    case SCREEN_LOADING:
        on_court = 0;
        in_frame = 0;
        break;
    case OPTIONS_VISIBLE:
        skip = 0;
        started = 1;
        on_court = 0;
        local = 0;
        break;
    case COURT_VISIBLE:
        started = on_court = 1;
        local = 0;
        matches++;
        entrance[4] = frame;
        opening_stage = 0;
        fprintf(trace, "N %u %u\n", R(cpu_mask), R16(match_seed));
        break;
    case FRAME_BEGIN:
        if (!on_court) {
            if (sequence == TITLE_SEQUENCE && started) {
                front_start = frame;
            }
            break;
        }
        begin = lastv;
        in_frame = 1;
        span = 0;
        begin_id = local;
        step_id = 0;
        break;
    case STEP_BEGIN:
        phys = counter;
        break;
    case STEP_END:
        ++steps;
        if (R(voice_sound)) {
            voice_count++;
        }
        if (R(sound)) {
            impact_count++;
        }
        if (R(voice_sound) && R(sound)) {
            simultaneous++;
        }
        step_id = 1;
        span = (counter - phys) / 2;
        emit_trace();
        break;
    case NEXT_SERVE:
        scored++;
        fprintf(trace, "S %u\n", R(server));
        break;
    case MATCH_WON:
        scored++;
        wins++;
        fprintf(trace, "W %u\n", R(server));
        break;
    case FRAME_END:
        if (!on_court && sequence == TITLE_SEQUENCE && front_start && local > 1) {
            if (front_start != (unsigned)frame) {
                front_gaps++;
            }
            unsigned cost = (unsigned)((counter - lastv) / 2);
            if (cost > front_max) {
                front_max = cost;
            }
            ++front_tasks;
        }
        front_start = 0;
        if (in_frame) {
            /* Measure from VBlank, including the OAM transfer and any interrupt service
             * time. */
            uint64_t elapsed = (counter - begin) / 2;
            if (elapsed > peak) {
                peak = elapsed;
            }
            if (local != begin_id || elapsed >= 70224) {
                misses++;
            }
            active++;
            timing += elapsed;
            fprintf(stats, "%d,%d,%llu,%llu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    matches, begin_id, (unsigned long long)elapsed, (unsigned long long)span,
                    step_id, R(hz), R(goal), R(cpu_mask), R(paused), R(wait_ticks), R(slow),
                    R(break_ticks), R(score1), R(score2), R(ended), R(audio), R16(ball),
                    ram.ball[13], ram.ball[18]);
            in_frame = 0;
        }
        break;
    }
    (void)gb;
    return true;
}
/* Start each script on a screen transition. All delays count emulated VBlanks, independent
 * of host speed. */
static unsigned keys(void) {
    if (skip) {
        if (sequence == TITLE_SEQUENCE) {
            static unsigned presses;
            return (++presses & 1) ? KEY_RIGHT : 0;
        }
        return sequence == LANGUAGE_TOUR ? KEY_START : KEY_SELECT;
    }
    if (!started) {
        return 0;
    }
    int n = local;
    if (sequence == CPU_RALLY || sequence == SOLO_RALLY) {
        /* Reproduce a specific RNG seed using button timing only. Set
         * 30 Hz and FREE with all sound enabled. The last RIGHT resets
         * idle, then START samples it after menu_wait refreshes. */
        if (on_court) {
            return 0;
        }
        if (n == 7 && sequence == CPU_RALLY) {
            return KEY_LEFT;
        }
        if (n == 15 || n == 31) {
            return KEY_DOWN;
        }
        if (n == 23 || n == 39) {
            return KEY_RIGHT;
        }
        return n == 39 + menu_wait ? KEY_START : 0;
    }
    if (sequence == LANGUAGE_TOUR) {
        if (on_court) {
            return (n == 225 || n == 236) ? KEY_START : 0;
        }
        // Test wraparound, choose a language, cycle through the previous
        // language in Options, then return to the title and start a match.
        if (frame == 4 || frame == 66) {
            return KEY_LEFT;
        }
        if (frame == 12 || frame == 74 ||
            (frame >= 18 && frame % 6 == 0 && (unsigned)frame < 18 + 6 * target_language)) {
            return KEY_RIGHT;
        }
        if (frame == 50) {
            return KEY_SELECT;
        }
        if (frame == 58) {
            return KEY_UP;
        }
        if (frame == 82) {
            return KEY_DOWN;
        }
        if (frame == 92) {
            return KEY_B;
        }
        return frame == 112 ? KEY_START : 0;
    }
    if (!on_court) {
        if (sequence == TITLE_SEQUENCE) {
            if (opening_stage != 3) {
                return 0;
            }
            if (n == 45) {
                return KEY_DOWN;
            }
            if (n == 88) {
                return KEY_UP;
            }
            return n == 125 ? KEY_START : 0;
        }
        switch (sequence) {
        case CPU_DEMO: /* Demo, 30 Hz, five points. */
            if (n == 7 || n == 39 || n == 47) {
                return KEY_LEFT;
            }
            if (n == 15 || n == 31) {
                return KEY_DOWN;
            }
            if (n == 23) {
                return KEY_RIGHT;
            }
            return n == 55 ? KEY_START : 0;
        case RIGHT_PRACTICE: /* P2, 20 Hz, practice. */
            if (n == 7 || n == 39) {
                return KEY_RIGHT;
            }
            if (n == 15 || n == 31) {
                return KEY_DOWN;
            }
            if (n == 23) {
                return KEY_LEFT;
            }
            return n == 47 ? KEY_START : 0;
        case AUTO_DEMO:
            if (n == 7) {
                return KEY_LEFT;
            }
            return n == 39 ? KEY_START : 0;
        case MUSIC_TEST: /* Endless practice, music only, no pause at frame 440. */
            if (n == 7 || n == 15 || n == 31) {
                return KEY_DOWN;
            }
            if (n == 23 || n == 39 || n == 47) {
                return KEY_RIGHT;
            }
            return n == 55 ? KEY_START : 0;
        default:
            return n == 16 ? KEY_START : 0;
        }
    }
    if (sequence == CPU_DEMO || sequence == AUTO_DEMO || sequence == TITLE_SEQUENCE ||
        sequence == MUSIC_TEST) {
        return 0;
    }
    if (n == 440 || n == 493) {
        return KEY_START;
    }
    if (n > 440 && n < 493) {
        return 0;
    }
    if (n < 171) {
        return 0;
    }
    return (n % 127 < 65 ? KEY_RIGHT : KEY_LEFT) | ((n % 83) < 9 ? KEY_A : 0) |
           ((n % 41) == 5 ? KEY_B : 0) | (n % 31 > 26 ? KEY_DOWN : 0);
}
static FILE *output(const char *suffix) {
    char file[640];
    snprintf(file, sizeof file, "%s.%s", prefix, suffix);
    FILE *f = fopen(file, "wb");
    assert(f);
    return f;
}
int main(int argc, char **argv) {
    if (argc != 9 && argc != 10) {
        fprintf(stderr, "usage: sameboy ROM NOI BOOT dmg|cgb profile frames output_prefix "
                        "video_frames [language|menu_wait]\n");
        return 2;
    }
    int cgb = !strcmp(argv[4], "cgb");
    sequence = atoi(argv[5]);
    int limit = atoi(argv[6]);
    capture = atoi(argv[8]);
    if (sequence == CPU_RALLY || sequence == SOLO_RALLY) {
        assert(argc == 10);
        menu_wait = atoi(argv[9]);
        assert(menu_wait > 1 && menu_wait < 448);
    } else if (argc == 10) {
        target_language = atoi(argv[9]);
    }
    assert(target_language < LANGUAGE_COUNT);
    snprintf(prefix, sizeof prefix, "%s", argv[7]);
    GB_gameboy_t *gb = GB_init(GB_alloc(), cgb ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
    GB_set_log_callback(gb, diag);
    GB_set_turbo_mode(gb, true, true);
    GB_set_emulate_joypad_bouncing(gb, false);
    GB_set_pixels_output(gb, pixels);
    GB_set_rgb_encode_callback(gb, color);
    GB_set_color_correction_mode(gb, GB_COLOR_CORRECTION_DISABLED);
    if (!cgb) {
        GB_set_palette(gb, &GB_PALETTE_GREY);
    }
    GB_set_vblank_callback(gb, vblank);
    GB_set_sample_rate(gb, 32768);
    GB_apu_set_sample_callback(gb, sample_cb);
    if (GB_load_boot_rom(gb, argv[3]) || GB_load_rom(gb, argv[1])) {
        return 3;
    }
    uint8_t *w = GB_get_direct_access(gb, GB_DIRECT_ACCESS_RAM, NULL, NULL);
    oam = GB_get_direct_access(gb, GB_DIRECT_ACCESS_OAM, NULL, NULL);
    ram = inspect_cartridge(argv[2], w);
    trace = output("trace");
    stats = output("csv");
    fprintf(stats, "match,frame,elapsed,physics,tick,hz,goal,cpu,paused,ready,slow,intermission,"
                   "left,right,ended,audio,x,y,power\n");
    if (capture) {
        vid = output("rgba");
    }
    if (capture || sequence == MUSIC_TEST) {
        snd = output("pcm");
    }
    GB_set_write_memory_callback(gb, write_cb);
    while (frame < limit && counter < (uint64_t)(limit + 1500) * 140448) {
        counter += GB_run(gb);
        if (frame_end) {
            frame_end = 0;
            GB_set_key_mask(gb, keys());
        }
    }
    if (sequence == LANGUAGE_TOUR) {
        assert(checks == 13);
    }
    int is_color = GB_is_cgb_in_cgb_mode(gb);
    int fast = cgb ? (GB_safe_read_memory(gb, 0xff4d) >> 7) : 0;
    printf("%s cgb=%d double=%d frames=%d active=%llu steps=%llu points=%d wins=%d pause=%d "
           "peak=%llu mean=%llu misses=%llu OAM=%d line=%d audio=%llu/%llu PC=%04x\n",
           prefix, is_color, fast, frame, (unsigned long long)active, (unsigned long long)steps,
           scored, wins, paused_frames, (unsigned long long)peak,
           (unsigned long long)(timing / (active ? active : 1)), (unsigned long long)misses,
           oam_max, line_max, (unsigned long long)loud, (unsigned long long)samples_match,
           GB_get_registers(gb)->pc);
    if (sequence == TITLE_SEQUENCE) {
        printf("Opening VBlanks %d %d %d %d\n", entrance[1], entrance[2], entrance[3], entrance[4]);
        printf("Front tasks=%u peak=%u gaps=%u\n", front_tasks, front_max, front_gaps);
    }
    printf("Scroll writes=%u late=%u max_lines=%u\n", scroll_writes, late_scroll, max_delay);
    printf("Beach pending=%u\n", queued_beach);
    printf("Events voice=%d impact=%d simultaneous=%d\n", voice_count, impact_count, simultaneous);
    picture("last");
    fclose(trace);
    fclose(stats);
    if (vid) {
        fclose(vid);
    }
    if (snd) {
        fclose(snd);
    }
    GB_free(gb);
    GB_dealloc(gb);
    return frame != limit || !steps || !loud || line_max > 10 || cgb != is_color || fast ||
           misses || queued_beach > 6;
}
