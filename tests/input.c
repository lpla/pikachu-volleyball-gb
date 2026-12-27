/* Independent observer for the existing cartridge. Use only a normal boot,
 * button events and snapshots made by SameBoy. No RAM writes or ROM patches.
 * The project's probe is a trace marker, not a way to control the game. */
#include <sameboy/gb.h>
#include "keys.h"
#include "game.h"
#include "font.inc"
#include "cartridge.h"

enum { REFRESH = 140448, PHASES = 12 }; /* GB_run uses units of 1/8388608 s. */
static GB_gameboy_t *machine;
static Cartridge view;
static uint32_t pixels[160 * 144];
static uint8_t *state;
static size_t state_size;
static uint64_t now, release_time, second_time;
static unsigned polls, hit_steps, failures, steps;
static bool intro;
static const char *model;

static uint32_t rgb(GB_gameboy_t *g, uint8_t r, uint8_t green, uint8_t b) {
    (void)g;
    return r | green << 8 | b << 16;
}

/* JOYP selects the four face buttons with bit 5 low, bit 4 high.
 * Include the extra samples taken while the LCD is stopped.
 * STEP_BEGIN follows the decoding of player 1's inputs. Look for B in the
 * input actually delivered to the game, not a change to the emulator pad. */
static bool observe(GB_gameboy_t *g, uint16_t address, uint8_t value) {
    (void)g;
    if (address == 0xff00 && (value & 0x30) == 0x10 && now >= release_time && now < second_time) {
        polls++;
    }
    if (address != PROBE_ADDRESS) {
        return true;
    }
    if (value == STUDIO_VISIBLE) {
        intro = true;
    }
    if (value == STEP_BEGIN) {
        steps++;
    }
    if (value == STEP_BEGIN && (*view.pad & KEY_B)) {
        hit_steps++;
    }
    return true;
}

/* Reading the whole game in units of GB_run_frame would distort a press
 * if the game turned the display off to replace a menu. Use elapsed time. */
static void run_for(unsigned key, unsigned units) {
    GB_set_key_mask(machine, key);
    uint64_t end = now + units;
    while (now < end) {
        now += GB_run(machine);
    }
}

static void press(unsigned key, unsigned frames) {
    run_for(key, frames * REFRESH);
}
static void tap(unsigned key, unsigned rest) {
    press(key, 2);
    press(0, rest);
}
static void restore(void) {
    assert(!GB_load_state_from_buffer(machine, state, state_size));
    now = release_time = second_time = polls = hit_steps = 0;
}

static bool playing(void) {
    return *view.screen == FADE || *view.screen == MATCH;
}
static bool language_row(void) {
    return *view.screen == MENU && *view.cursor == 4;
}
static bool spanish_title(void) {
    return *view.screen == FRONT && *view.language == 4;
}

/* Each trial starts from the same emulated state. Vary the onset by
 * 1/12 of a refresh to avoid relying on a single alignment with VBlank. */
static void pair(const char *test, unsigned first, unsigned second, bool (*success)(void)) {
    GB_save_state_to_buffer(machine, state);
    for (unsigned gap = 2; gap <= 8; gap += 2) {
        for (unsigned phase = 0; phase < PHASES; phase++) {
            restore();
            run_for(0, phase * REFRESH / PHASES);
            press(first, 4);
            release_time = now;
            second_time = now + gap * REFRESH;
            press(0, gap);
            bool lcd_on = (GB_read_memory(machine, 0xff40) & 128) != 0;
            press(second, 4);
            press(0, 19);
            failures += !success();
            printf("%s,%s,%u,%u,4,%u,%d,%d,\n", model, test, gap, phase, polls, lcd_on, success());
        }
    }
    restore();
}

/* Check a complete pause cycle on both fast and slow button sequences.
 * No tick, B press or tip may escape. The side marker shares the same
 * tile region, so compare all 25 glyphs, not just the overwritten 20. */
static void pause_cycles(void) {
    const uint8_t *vram = GB_get_direct_access(machine, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
    const uint8_t *patterns = vram + 0x1000;
    const uint8_t *last_row = vram + 0x1800 + 17 * 32;
    uint8_t letters[25 * 16], normal[20];
    memcpy(letters, patterns, sizeof letters);
    memcpy(normal, last_row, sizeof normal);
    for (unsigned i = 0; i < 32; ++i) {
        tap(KEY_START, 3);
        assert(*view.paused);
        unsigned at_pause = steps;
        unsigned before_b = hit_steps;
        assert(!memcmp(patterns, pause_rows[4][0], 320));
        tap(KEY_A, 3);
        assert(!memcmp(patterns, pause_rows[4][2], 320));
        if (i % 3) {
            tap(i % 3 == 1 ? KEY_B : KEY_A, 3);
            assert(!memcmp(patterns, pause_rows[4][0], 320));
        }
        press(0, i % 7);
        assert(*view.paused && steps == at_pause);
        tap(KEY_START, 4);
        assert(!*view.paused && hit_steps == before_b);
        assert(!memcmp(letters, patterns, sizeof letters));
        assert(!memcmp(normal, last_row, sizeof normal));
    }
    assert(steps > 0);
    tap(KEY_START, 4);
    tap(KEY_A, 4);
    tap(KEY_SELECT, 21);
    assert(spanish_title());
}

/* Start each trial on a physical VBlank, not at an arbitrary delay
 * from the title. One game step spans several LCD refreshes. Sweep
 * both the phase within a refresh and which refresh we start on. */
static void sweep_hits(bool bounce) {
    tap(KEY_START, 30);
    assert(*view.screen == FRONT);
    tap(KEY_START, 110);
    assert(*view.screen == MATCH && *view.hz == 25);
    for (unsigned i = 0; i < 180 && *view.wait_ticks; ++i) {
        press(0, 1);
    }
    assert(!*view.wait_ticks);
    GB_run_frame(machine);
    puts("model,bounce,offset,phase,width,expected,steps_with_b");
    unsigned trials = 0;
    for (unsigned offset = 0; offset < 12; ++offset) {
        GB_save_state_to_buffer(machine, state);
        for (unsigned phase = 0; phase < 64; ++phase) {
            /* The last two cases also catch false repeats on release
             * and two taps merged into a single smash. */
            static const unsigned widths[] = {1, 2, 15, 3};
            unsigned cases = offset < 4 ? 4 : 2;
            for (unsigned i = 0; i < cases; ++i) {
                unsigned expected = i == 3 ? 2 : 1;
                restore();
                run_for(0, phase * REFRESH / 64);
                for (unsigned n = 0; n < expected; ++n) {
                    press(KEY_B, widths[i]);
                    press(0, 6);
                }
                failures += hit_steps != expected;
                ++trials;
                printf("%s,%u,%u,%u,%u,%u,%u\n", model, bounce, offset, phase, widths[i], expected,
                       hit_steps);
            }
        }
        restore();
        GB_run_frame(machine);
    }
    fprintf(stderr, "%s bounce=%u trials=%u failures=%u\n", model, bounce, trials, failures);
    assert(trials == 2048 && !failures);
}

/* Keep emulator diagnostics out of the machine-readable test results. */
static void diagnostic(GB_gameboy_t *gb, const char *line, GB_log_attributes_t flags) {
    (void)gb;
    (void)flags;
    fputs(line, stderr);
}

int main(int argc, char **argv) {
    bool sweep = argc == 4;
    bool bounce = sweep && !strcmp(argv[3], "--bounce");
    assert(argc == 3 || (sweep && (bounce || !strcmp(argv[3], "--sweep"))));
    model = argv[1];
    GB_model_t type = !strcmp(model, "mgb")   ? GB_MODEL_MGB
                      : !strcmp(model, "dmg") ? GB_MODEL_DMG_B
                                              : GB_MODEL_CGB_E;
    machine = GB_init(GB_alloc(), type);
    GB_set_log_callback(machine, diagnostic);
    GB_set_turbo_mode(machine, true, true);
    GB_set_pixels_output(machine, pixels);
    GB_set_rgb_encode_callback(machine, rgb);
    GB_set_emulate_joypad_bouncing(machine, bounce);
    assert(!GB_load_boot_rom(machine, argv[2]));
    assert(!GB_load_rom(machine, "build/PikaVolley.gb"));
    view = inspect_cartridge("build/base.noi",
                             GB_get_direct_access(machine, GB_DIRECT_ACCESS_RAM, NULL, NULL));
    GB_set_write_memory_callback(machine, observe);
    while (!intro) {
        now += GB_run(machine);
        assert(now < 800ULL * REFRESH);
    }
    press(0, 13);
    state_size = GB_get_save_state_size(machine);
    state = malloc(state_size);
    assert(state);
    if (sweep) {
        sweep_hits(bounce);
        free(state);
        GB_free(machine);
        GB_dealloc(machine);
        return 0;
    }
    puts("model,keys,released_frames,phase,width,polls,lcd_on,passed,steps_with_b");
    pair("START-START", KEY_START, KEY_START, playing);
    pair("START-A", KEY_START, KEY_A, playing);
    pair("A-A", KEY_A, KEY_A, playing);

    /* A single held button must not be reinterpreted as two taps. */
    for (unsigned key = KEY_A; key <= KEY_START; key <<= 1) {
        if (key == KEY_SELECT) {
            continue;
        }
        restore();
        press(key, 24);
        press(0, 20);
        assert(*view.screen == FRONT);
    }
    tap(KEY_UP, 12);
    pair("A-UP", KEY_A, KEY_UP, language_row);
    tap(KEY_A, 20);
    assert(*view.screen == MENU);
    tap(KEY_UP, 12);
    assert(language_row());
    pair("LEFT-B", KEY_LEFT, KEY_B, spanish_title);

    tap(KEY_LEFT, 20);
    tap(KEY_B, 24);
    assert(spanish_title());
    tap(KEY_DOWN, 10);
    tap(KEY_START, 110);
    assert(*view.screen == MATCH && *view.hz == 25);
    while (*view.wait_ticks) {
        press(0, 1);
        assert(now < 600ULL * REFRESH);
    }
    press(0, 5);
    GB_save_state_to_buffer(machine, state);
    for (unsigned width = 1; width <= 2; width++) {
        for (unsigned offset = 0; offset < 32; offset++) {
            restore();
            press(0, offset);
            press(KEY_B, width);
            press(0, 6);
            failures += hit_steps != 1;
            printf("%s,B,,%u,%u,,,%d,%u\n", model, offset, width, hit_steps == 1, hit_steps);
        }
    }
    restore();
    steps = 0;
    pause_cycles();
    assert(!failures);
    fprintf(stderr,
            "PASS %s 240 pairs, 3 held buttons, 64 short hits, 32 pauses and exit from help\n",
            model);
    free(state);
    GB_free(machine);
    GB_dealloc(machine);
}
