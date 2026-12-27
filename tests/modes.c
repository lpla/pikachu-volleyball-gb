/* Only buttons enter the cartridge. Check story progress, serving sides,
 * totals, restarts and the cost of each gameplay refresh on both models. */
#include <sameboy/gb.h>
#include "keys.h"
#include "game.h"
#include "timing.h"
#include "modes.h"
#define EXTRA_WATCHED(X)                                                                           \
    X(idle)                                                                                        \
    X(demo_left)                                                                                   \
    X(series) X(mode_page) X(round_index) X(beach_id) X(human_total) X(opponent_total) X(held)     \
        X(leg) X(paired) X(two_legs) X(human_right)
#include "cartridge.h"
#include "font.inc"

static Cartridge ram;
#define R(k) (*ram.k)
static GB_gameboy_t *gb;
static uint64_t cycles, lastv, begin;
static uint32_t pixels[160 * 144];
static unsigned ready, done, count, ticks, peak, misses, late, active, lines, playing;
static unsigned channel[4], title_lines;
static const char *prefix;
static void capture(const char *id, int n) {
    char name[256];
    snprintf(name, sizeof name, "%s-%s%d.ppm", prefix, id, n);
    FILE *f = fopen(name, "wb");
    assert(f);
    fprintf(f, "P6\n160 144\n255\n");
    for (int i = 0; i < 160 * 144; i++) {
        fwrite(pixels + i, 1, 3, f);
    }
    fclose(f);
}
static uint32_t rgb(GB_gameboy_t *g, uint8_t r, uint8_t v, uint8_t b) {
    (void)g;
    return r | v << 8 | b << 16;
}
static void blank(GB_gameboy_t *g, GB_vblank_type_t type) {
    if (type != GB_VBLANK_TYPE_NORMAL_FRAME) {
        return;
    }
    lastv = cycles;
    int title = R(screen) == FRONT;
    if (!playing && !title) {
        return;
    }
    unsigned *peak_lines = title ? &title_lines : &lines;
    const uint8_t *oam = GB_get_direct_access(g, GB_DIRECT_ACCESS_OAM, NULL, NULL);
    unsigned char line[144] = {0};
    for (int i = 0; i < 40; i++) {
        int y = oam[4 * i] - 16;
        for (int j = y; j < y + (title ? 16 : 8); j++) {
            if (j >= 0 && j < 144) {
                if (++line[j] > *peak_lines) {
                    *peak_lines = line[j];
                }
            }
        }
    }
}
static bool mark(GB_gameboy_t *g, uint16_t addr, uint8_t val) {
    if (addr == PROBE_ADDRESS) {
        switch (val) {
        case SCREEN_LOADING:
            playing = 0;
            begin = 0;
            break;
        case STUDIO_VISIBLE:
            ready = 1;
            break;
        case COURT_VISIBLE:
            playing = 1;
            break;
        case FRAME_BEGIN:
            if (playing) {
                begin = lastv;
            }
            break;
        case STEP_END:
            ticks++;
            break;
        case FRAME_END:
            if (begin && playing) {
                unsigned elapsed = (cycles - begin) / 2;
                if (elapsed > peak) {
                    peak = elapsed;
                }
                if (elapsed >= 70224 || lastv != begin) {
                    if (misses < 8) {
                        fprintf(stderr, "late frame %u cost %u mode %u round %u tick %u\n", count,
                                elapsed, R(series), R(round_index), ticks);
                    }
                    misses++;
                }
                active++;
            }
            begin = 0;
            done = 1;
            break;
        }
    }
    if (R(screen) == FRONT && addr >= 0x8000 && addr < 0xa000 &&
        (GB_safe_read_memory(g, 0xff40) & 128) && (GB_safe_read_memory(g, 0xff41) & 3) == 3) {
        fprintf(stderr, "Title write in mode 3 at %04x frame %u\n", addr, count);
        exit(3);
    }
    if (!playing) {
        return true;
    }
    if (addr == 0xff43) {
        unsigned y = GB_safe_read_memory(g, 0xff44);
        if (y < 144 && (y < 16 || (y >= 20 && y < 32) || (y >= 40 && y < 56) ||
                        (y >= 61 && y < 72) || y >= 80)) {
            late++;
        }
    }
    if (addr >= 0x8000 && addr < 0xa000 && (GB_safe_read_memory(g, 0xff41) & 3) == 3) {
        fprintf(stderr, "VRAM blocked at %04x frame %u\n", addr, count);
        exit(3);
    }
    if (val & 128) {
        if (addr == 0xff14) {
            channel[0]++;
        }
        if (addr == 0xff19) {
            channel[1]++;
        }
        if (addr == 0xff1e) {
            channel[2]++;
        }
        if (addr == 0xff23) {
            channel[3]++;
        }
    }
    return true;
}
static void frame(unsigned k) {
    GB_set_key_mask(gb, k);
    done = 0;
    uint64_t start = cycles;
    while (!done) {
        cycles += GB_run(gb);
        if (cycles - start > 8000000) {
            fprintf(stderr, "timeout at %u PC %04x screen %d\n", count, GB_get_registers(gb)->pc,
                    R(screen));
            exit(2);
        }
    }
    ++count;
}
static void wait_frames(int n) {
    while (n-- > 0) {
        frame(0);
    }
}
static void tap(unsigned k) {
    frame(k);
    wait_frames(2);
}
/* The following seeds belong only to the test player. They produce
 * short winning rallies with ordinary movement, jumps and hits.
 * The ROM supplies all opponent actions and decides who scored. */
static uint32_t controller_state;
static unsigned vary(unsigned range) {
    controller_state = 1664525u * controller_state + 1013904223u;
    return (controller_state >> 7) % range;
}

static void win_rally(unsigned seed, unsigned expected) {
    controller_state = seed;
    unsigned jump = 1 + vary(17);
    unsigned high = vary(3);
    int bias = 0, last_press = -2;
    for (int t = 1; t <= 300; t++) {
        const Player player = read_player(ram.left);
        const Ball b = read_ball(ram.ball);
        int target = b.land > 215 ? 139 : b.land;
        int gap = b.land > 215 ? 4 : 5;
        int dir = player.x < target - gap ? KEY_RIGHT : player.x > target + gap ? KEY_LEFT : 0;
        if (t % 9 == 0) {
            bias = (int)vary(7) - 3;
        }
        if (bias == 3) {
            dir = 0;
        }
        int up = t == (int)jump;
        if (t > 26 && player.state == IDLE &&
            (vary(7) == 1 || (abs(b.x - player.x) < 30 && b.y < 122 && vary(2)))) {
            up = 1;
        }
        int smash = 0;
        if (!player.touch && player.state == JUMP && abs(b.x + b.vx - player.x) < 38 &&
            abs(b.y + b.vy - player.y) < 44 && vary(4) && t != last_press + 1) {
            smash = KEY_B;
            last_press = t;
            if (t < 22) {
                up = high != 0;
                dir = KEY_RIGHT;
            } else {
                up = vary(2);
                if (!vary(4)) {
                    dir = 0;
                }
            }
        }
        unsigned button = dir | (up ? KEY_UP : 0) | smash;
        unsigned before = ticks;
        do {
            frame(button);
        } while (ticks == before);
        assert(R(held) == button);
        if (t == 12 && R(score1) == 0) {
            capture("court", R(round_index));
        }
        if (R(on_floor)) {
            assert(t == (int)expected);
            return;
        }
    }
    assert(0 && "Expected the rally to end");
}

/* Pause on the first playable refresh, before the court starts fading
 * in. The controls must be readable, and resuming must leave the clock
 * and the original black palette exactly where the player stopped. */
static void pause_before_fade_in(void) {
    assert(R(wait_ticks) == FIRST_SERVE_STEPS);
    tap(KEY_START);
    wait_frames(2);
    assert(R(paused) && footer_visible(pixels));
    tap(KEY_A);
    wait_frames(2);
    assert(R(paused) && footer_visible(pixels));
    frame(KEY_START);
    assert(!R(paused) && R(wait_ticks) == FIRST_SERVE_STEPS);
    frame(0);
    for (unsigned i = 1; i < 160 * 144; ++i) {
        assert(pixels[i] == pixels[0]);
    }
}

static void start_point(void) {
    for (unsigned k = 0; k < 400 && (R(wait_ticks) || R(slow) || R(break_ticks)); k++) {
        frame(0);
    }
    assert(!R(wait_ticks) && !R(slow) && !R(break_ticks) && !R(ended));
}
/* Read the live background after each direction change. On the wide
 * labels the center must stay identical while the two badges trade
 * places. English and Spanish change only the words in the middle. */
static void check_sides(unsigned language) {
    const uint8_t *map = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
    uint8_t left[2][14];
    for (unsigned y = 0; y < 2; ++y) {
        memcpy(left[y], map + 0x1903 + y * 32, 14);
    }
    tap(KEY_LEFT);
    assert(!R(human_right));
    tap(KEY_RIGHT);
    assert(R(human_right) && R(language) == language && R(screen) == FRONT);
    capture("right", language);
    for (unsigned y = 0; y < 2; ++y) {
        const uint8_t *row = map + 0x1903 + y * 32;
        if (language == 0 || language == 4) {
            assert(!memcmp(row, left[y], 4) && !memcmp(row + 10, left[y] + 10, 4));
            assert(memcmp(row + 4, left[y] + 4, 6));
        } else {
            assert(memcmp(row, row + 12, 2));
            assert(!memcmp(row, left[y] + 12, 2) && !memcmp(row + 12, left[y], 2));
            assert(!memcmp(row + 2, left[y] + 2, 10));
        }
    }
    tap(KEY_LEFT);
    assert(!R(human_right));
    for (unsigned y = 0; y < 2; ++y) {
        assert(!memcmp(map + 0x1903 + y * 32, left[y], 14));
    }
    tap(KEY_RIGHT);
}

static void menu(void) {
    for (unsigned i = 0; i < 5; ++i) {
        wait_frames(17);
        capture("title", i);
        assert(!R(human_right));
        check_sides(i);
        tap(KEY_SELECT);
        assert(R(human_right));
        assert(R(language) == i && R(screen) == FRONT);
        tap(KEY_DOWN);
        tap(KEY_A);
        assert(!R(human_right));
        assert(R(screen) == PICK_ROLE && !R(cursor));
        capture("link", i);
        tap(KEY_DOWN);
        assert(R(cursor) == 1 && R(language) == i);
        tap(KEY_B);
        tap(KEY_DOWN);
        wait_frames(35);
        capture("menu", i);
        tap(KEY_DOWN); /* Options follows Story. */
        wait_frames(15);
        capture("fourth", i);
        tap(i ? KEY_A : KEY_START);
        assert(R(screen) == MENU && R(cursor) == 0);
        tap(KEY_START);
        if (!i) {
            wait_frames(700); /* Outlast even the old 20 Hz attract timer. */
        }
        assert(R(screen) == MENU && !R(two_legs) && R(cursor) == 0);
        capture("options", i);
        tap(KEY_DOWN);
        tap(KEY_DOWN);
        for (unsigned j = 1; j <= MUSIC_COUNT; j++) {
            tap(KEY_RIGHT);
            assert(R(audio) == j % MUSIC_COUNT && R(effects));
            if (R(audio) == GB_AUDIO) {
                capture("gb", i);
            }
        }
        tap(KEY_LEFT);
        assert(R(audio) == MUSIC_OFF && R(effects));
        tap(KEY_DOWN);
        tap(KEY_RIGHT);
        assert(!R(effects) && R(audio) == MUSIC_OFF);
        tap(KEY_LEFT);
        tap(KEY_UP);
        tap(KEY_RIGHT);
        assert(R(effects) && R(audio) == PCM_AUDIO);
        tap(KEY_DOWN);
        tap(KEY_DOWN);
        assert(R(cursor) == 4);
        tap(KEY_A);
        assert(R(language) == (i + 1) % 5 && R(screen) == MENU && R(cursor) == 4);
        tap(KEY_B);
        assert(R(screen) == FRONT && R(play_mode) == SOLO);
        tap(KEY_DOWN); /* Wrap to Classic. */
    }
}

static void launch(void) {
    tap(KEY_A);
    for (int k = 0; k < 150 && R(screen) == FADE; k++) {
        frame(0);
    }
    assert(R(screen) == MATCH);
}

/* Win Dawn, deliberately lose at Noon, then finish a fresh run.
 * A retry on the same beach must fail the next launch assertions. */
static void story(void) {
    static const unsigned seeds[][3] = {
        {613, 2, 23}, {65, 11, 47}, {139, 26, 139}, {139, 28, 139}, {139, 28, 139}};
    static const unsigned steps[][3] = {
        {131, 85, 92}, {66, 88, 63}, {98, 91, 100}, {98, 93, 98}, {98, 93, 98}};
    static const unsigned beaches[] = {DAWN, NOON, SUNSET, DUSK, NIGHT};
    tap(KEY_DOWN);
    tap(KEY_DOWN);
    launch();
    assert(R(series) == STORY && !R(round_index));
    assert(word_at(ram.match_seed) == 23343);
    start_point();
    win_rally(613, 131);
    start_point();
    win_rally(28, 32);
    start_point();
    win_rally(30, 81);
    wait_frames(75);
    tap(KEY_START);
    assert(R(mode_page) == NEXT_ROUND);
    launch();
    assert(R(round_index) == 1 && R(beach_id) == NOON);
    for (unsigned t = 0; t < 18000 && !R(ended); ++t) {
        frame(KEY_RIGHT);
    }
    assert(R(ended) && R(score2) == STORY_POINTS);
    wait_frames(75);
    tap(KEY_START);
    assert(R(screen) == MODES && R(mode_page) == GAME_OVER);
    capture("loss", 1);

    for (unsigned i = 0; i < STORY_LENGTH; ++i) {
        launch();
        assert(!R(leg) && !R(human_total) && !R(opponent_total));
        assert(R(screen) == MATCH && R(series) == STORY && R(cpu_mask) == CPU_RIGHT);
        assert(R(round_index) == i && R(hz) == 25 && R(goal) == 3 && R(beach_id) == beaches[i]);
        for (unsigned point = 0; point < 3; ++point) {
            start_point();
            assert(R(server) == !(point & 1));
            if (!point) {
                /* The LCD still shows the last Game Start frame until
                 * its next refresh. No simulation tick is due yet. */
                capture("start", i);
            }
            win_rally(seeds[i][point], steps[i][point]);
            assert(R(score1) == point + 1 && R(score2) == 0);
        }
        assert(R(ended));
        wait_frames(75);
        tap(KEY_START);
        assert(R(screen) == MODES && R(mode_page) == (i == 4 ? COMPLETE : NEXT_ROUND));
        assert(R(human_total) == 3 && R(opponent_total) == 0);
        capture("result", i);
    }
    tap(KEY_A);
    assert(R(screen) == MODES && R(mode_page) == CREDITS && R(series) == STORY);
    wait_frames(40);
    capture("credits", R(language));
    tap(KEY_A);
    assert(R(screen) == FRONT && R(series) == CLASSIC && R(beach_id) == NOON);
}

/* The return leg swaps sides. Verify the direction in the actual tiles
 * and keep the nearby player marker intact, even with Story's counter. */
static void side_help(unsigned side, unsigned picture) {
    const uint8_t *vram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
    const uint8_t *font = vram + 0x1000;
    uint8_t before[25 * 16];
    memcpy(before, font, sizeof before);
    tap(KEY_START);
    assert(R(paused));
    unsigned stopped = ticks;
    assert(!memcmp(font, pause_rows[R(language)][0], 320));
    tap(KEY_A);
    assert(!memcmp(font, pause_rows[R(language)][2 + side], 320));
    assert(!memcmp(font + 320, before + 320, sizeof before - 320));
    capture("aim", picture);
    tap(KEY_B);
    assert(!memcmp(font, pause_rows[R(language)][0], 320));
    assert(ticks == stopped);
    tap(KEY_START);
    assert(!R(paused));
    assert(!memcmp(font, before, sizeof before));
}

/* A missed serve is a legal point. Run to the net on both sides
 * to finish a pair by sending buttons alone. */
static void legs(unsigned story_game, unsigned first_right) {
    unsigned seed = 0, human = 0, opponent = 0;
    for (unsigned i = 0; i < 2; ++i) {
        unsigned side = first_right ^ i;
        unsigned picture = 4 * first_right + story_game * 2 + i;
        launch();
        assert(!read_player(ram.left).stand && !read_player(ram.right).stand);
        assert(R(paired) && R(leg) == i && R(round_index) == 0);
        assert(R(series) == story_game && R(cpu_mask) == (side ? CPU_LEFT : CPU_RIGHT));
        assert(R(human_right) == side);
        if (!i) {
            seed = word_at(ram.match_seed);
        }
        assert(seed == word_at(ram.match_seed));
        assert(R(server) == story_game &&
               read_ball(ram.ball).x == (story_game ? COURT_WIDTH - 56 : 56));
        assert(R(goal) == (story_game ? 3 : 15) && R(hz) == 25);
        start_point();
        wait_frames(2);
        capture("serve", picture);
        side_help(side, picture);
        for (unsigned t = 0; t < 18000 && !R(ended); ++t) {
            frame(side ? KEY_LEFT : KEY_RIGHT);
        }
        assert(R(ended));
        human += side ? R(score2) : R(score1);
        opponent += side ? R(score1) : R(score2);
        wait_frames(48);
        capture("end", picture);
        tap(KEY_START);
        assert(R(screen) == MODES && R(mode_page) == (!i           ? SWITCH_SIDES
                                                      : story_game ? GAME_OVER
                                                                   : COMPLETE));
        assert(R(human_total) == human && R(opponent_total) == opponent);
        capture("leg", picture);
    }
    if (story_game) {
        launch();
        assert(!R(leg) && R(paired) && !R(human_total) && !R(opponent_total));
        tap(KEY_START);
        tap(KEY_SELECT);
    } else {
        tap(KEY_A);
    }
    assert(R(screen) == FRONT && R(series) == CLASSIC && R(beach_id) == NOON);
    assert(R(goal) == 15 && R(two_legs) && !R(paired));
}

static void format(void) {
    tap(KEY_DOWN); /* Story to Options */
    tap(KEY_A);
    tap(KEY_A);
    assert(R(two_legs) && R(cursor) == 0);
    capture("format", 0);
    tap(KEY_B);
    tap(KEY_UP);
    legs(STORY, 0);
    tap(KEY_UP);
    tap(KEY_UP);
    legs(CLASSIC, 0);
    /* Change the common settings, then play Classic and Story.
     * Only the point limit is supposed to change between them. */
    tap(KEY_UP);
    tap(KEY_A);
    tap(KEY_DOWN);
    tap(KEY_RIGHT);
    tap(KEY_DOWN);
    tap(KEY_RIGHT);
    tap(KEY_DOWN);
    tap(KEY_LEFT);
    tap(KEY_DOWN);
    tap(KEY_LEFT);
    assert(R(cursor) == 4 && R(language) == 4);
    capture("format", 1);
    tap(KEY_B);
    tap(KEY_DOWN);
    launch();
    assert(R(cpu_mask) == CPU_RIGHT && R(paired) && !R(human_right));
    assert(R(goal) == 15 && R(hz) == 30 && R(audio) == GB_AUDIO && !R(effects));
    tap(KEY_START);
    tap(KEY_SELECT);
    assert(R(screen) == FRONT && R(two_legs));
    tap(KEY_UP);
    capture("spanish", 1);
    tap(KEY_UP);
    capture("spanish", 2);
    launch();
    assert(R(series) == STORY && R(goal) == 3 && R(hz) == 30 && R(paired));
    assert(R(audio) == GB_AUDIO && !R(effects));
    start_point();
    wait_frames(500);
    capture("spanish", 3);
    tap(KEY_START);
    tap(KEY_SELECT);
    assert(R(screen) == FRONT && R(hz) == 30 && R(goal) == 15);
}

/* One countdown update is one call of the PC dispatcher, not one
 * physics step or one LCD refresh. Use the hardware clock directly
 * instead of calling the cartridge's phase accumulator. */
static void enter_demo(void) {
    unsigned idle = word_at(ram.idle);
    assert(R(screen) == FRONT && idle < 538);
    wait_frames(537 - idle);
    assert(R(screen) == FRONT && word_at(ram.idle) == 537);
    frame(0);
    assert(R(screen) == FADE);
    for (int i = 0; i < 150 && R(screen) == FADE; ++i) {
        frame(0);
    }
    assert(R(screen) == MATCH && R(cpu_mask) == CPU_BOTH && !R(paired));
    assert(R(wait_ticks) == 71 && word_at(ram.demo_left) == 900);
}

static void demo(unsigned rate) {
    tap(KEY_UP);
    tap(KEY_A);
    tap(KEY_DOWN);
    if (rate != 25) {
        tap(rate == 30 ? KEY_RIGHT : KEY_LEFT);
    }
    assert(R(hz) == rate);
    tap(KEY_B);
    tap(KEY_DOWN);
    enter_demo();
    unsigned updates = 0, slow_steps = 0, serves = 0, fades = 0;
    unsigned start = count;
    uint64_t phase = 0;
    while (updates < 900) {
        assert(R(screen) == MATCH && count - start < 3600);
        phase += 70224 * rate;
        unsigned before = ticks;
        if (phase >= 4194304) {
            phase -= 4194304;
            if (!R(slow) || (R(slow) - 1) % (rate / 5) == 0) {
                ++updates;
                /* Update 900 exits instead of dispatching a phase. */
                if (updates < 900) {
                    slow_steps += !!R(slow);
                    fades += !!R(break_ticks);
                    serves += !!R(wait_ticks);
                }
            }
        }
        frame(0);
        assert(word_at(ram.demo_left) == 900 - updates);
        if (updates == 900) {
            assert(ticks == before && R(screen) == INTRO);
        }
    }
    printf("demo hz=%u frames=%u updates=%u preparation=%u slow=%u fade=%u physics=%u\n", rate,
           count - start, updates, serves, slow_steps, fades, ticks);
    assert(serves > 71 && slow_steps >= 6 && fades >= 5 && ticks + serves + fades == 899);
    wait_frames(60);
    assert(R(screen) == INTRO);
    capture("studio", rate);
}

static void exit_match(void) {
    tap(KEY_START);
    assert(R(paused));
    tap(KEY_SELECT);
    assert(!R(paused) && !R(human_right) && R(screen) == FRONT);
}

/* Both histories lead to the same inputs and initial seed in game two.
 * Obtain stand=1 from a real rally, without writing memory. The second
 * serve has boldness 3, matching the two Windows observations. */
static void standby(unsigned warm) {
    assert(!word_at(ram.idle));
    wait_frames(83);
    launch();
    assert(word_at(ram.match_seed) == 37357 && !read_player(ram.right).stand);
    if (warm) {
        while (ticks < 56) {
            frame(0);
        }
    }
    assert(read_player(ram.right).stand == warm);
    exit_match();
    assert(word_at(ram.idle) <= 4);
    wait_frames(4 - word_at(ram.idle));
    launch();
    assert(word_at(ram.match_seed) == 24997 && read_player(ram.right).stand == warm);
    assert(read_player(ram.right).bold == 3 && !read_player(ram.left).stand);
    assert(!R(score1) && !R(score2) && !R(server) && !R(paused));
    char path[256];
    snprintf(path, sizeof path, "%s-%s.csv", prefix, warm ? "warm" : "cold");
    FILE *f = fopen(path, "w");
    assert(f);
    fprintf(f, "step,xBall,yBall,vx,vy,landing,xR,yR,bold,stand,rng\n");
    for (unsigned i = 0; i <= 56; ++i) {
        if (i) {
            unsigned before = ticks;
            while (ticks == before) {
                frame(0);
            }
        }
        Player p = read_player(ram.right);
        Ball b = read_ball(ram.ball);
        fprintf(f, "%u,%d,%u,%d,%d,%d,%d,%u,%u,%u,%u\n", i, b.x, b.y, b.vx, b.vy, b.land, p.x, p.y,
                p.bold, p.stand, word_at(ram.rng));
    }
    fclose(f);
    Ball b = read_ball(ram.ball);
    assert(b.x == 266 && b.y == 216 && b.vy == -21 && b.vx == (warm ? -1 : -5));
    assert(read_player(ram.right).x == (warm ? 270 : 282));
    assert(read_player(ram.right).stand == !warm);
    printf("game 2 seed=%u initial stand=%u tick 56 xR=%d vx=%d\n", word_at(ram.match_seed), warm,
           read_player(ram.right).x, b.vx);
}

static void continuity(void) {
    const unsigned exits[] = {KEY_START, KEY_SELECT, KEY_A, KEY_B};
    unsigned l = 0, r = 0;
    for (int i = 0; i < 4; ++i) {
        enter_demo();
        assert(read_player(ram.left).stand == l && read_player(ram.right).stand == r);
        for (int n = 0; n < 1350 && !read_player(ram.left).stand; ++n) {
            frame(0);
        }
        l = read_player(ram.left).stand;
        r = read_player(ram.right).stand;
        assert(R(screen) == MATCH);
        tap(exits[i]);
        assert(R(screen) == FRONT && !R(human_right));
        tap(i & 1 ? KEY_LEFT : KEY_RIGHT);
        launch();
        assert(R(cpu_mask) == (i & 1 ? CPU_RIGHT : CPU_LEFT));
        assert(read_player(ram.left).stand == l && read_player(ram.right).stand == r);
        assert(!word_at(ram.demo_left));
        exit_match();
        printf("demo exit %u, retained %u/%u\n", exits[i], l, r);
    }
    assert(l || r);
    tap(KEY_DOWN);
    tap(KEY_DOWN);
    launch();
    assert(R(series) == STORY && !read_player(ram.left).stand && !read_player(ram.right).stand);
    exit_match();
    tap(KEY_DOWN);
    tap(KEY_A);
    tap(KEY_A);
    tap(KEY_B);
    tap(KEY_DOWN);
    tap(KEY_RIGHT);
    legs(CLASSIC, 1);
    tap(KEY_UP);
    tap(KEY_A);
    tap(KEY_A);
    tap(KEY_B);
    tap(KEY_DOWN);
    launch();
    assert(!R(paired) && read_player(ram.left).stand == l && read_player(ram.right).stand == r);
}

int main(int argc, char **argv) {
    assert(argc == 6 || argc == 7);
    setbuf(stdout, NULL);
    prefix = argv[5];
    int cgb = !strcmp(argv[4], "cgb");
    gb = GB_init(GB_alloc(), cgb ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
    GB_set_turbo_mode(gb, true, true);
    GB_set_emulate_joypad_bouncing(gb, false);
    GB_set_pixels_output(gb, pixels);
    GB_set_rgb_encode_callback(gb, rgb);
    GB_set_vblank_callback(gb, blank);
    GB_set_color_correction_mode(gb, GB_COLOR_CORRECTION_DISABLED);
    if (!cgb) {
        GB_set_palette(gb, &GB_PALETTE_GREY);
    }

    assert(!GB_load_boot_rom(gb, argv[3]) && !GB_load_rom(gb, argv[1]));
    ram = inspect_cartridge(argv[2], GB_get_direct_access(gb, GB_DIRECT_ACCESS_RAM, NULL, NULL));
    GB_set_write_memory_callback(gb, mark);
    while (!ready && cycles < 140448 * 800ULL) {
        cycles += GB_run(gb);
    }
    assert(ready);
    if (argc == 7) {
        frame(KEY_START);
        assert(R(screen) == FRONT && !R(human_right));
        if (!strcmp(argv[6], "cold") || !strcmp(argv[6], "warm")) {
            standby(!strcmp(argv[6], "warm"));
        } else if (!strcmp(argv[6], "session")) {
            continuity();
        } else if (!strcmp(argv[6], "double")) {
            frame(0);
            frame(KEY_RIGHT | KEY_START);
            for (int i = 0; i < 150 && R(screen) == FADE; ++i) {
                frame(0);
            }
            assert(R(screen) == MATCH && R(cpu_mask) == CPU_LEFT && R(human_right));
            assert(!R(server) && read_ball(ram.ball).x == 56);
            pause_before_fade_in();
            start_point();
            side_help(1, 6);
            unsigned before = ticks;
            while (ticks == before) {
                frame(KEY_LEFT | KEY_A);
            }
            assert(read_input(ram.in2).x == -1 && read_input(ram.in2).y == -1);
        } else {
            demo(atoi(argv[6]));
        }
        printf("%s %s misses=%u late=%u line=%u\n", argv[4], argv[6], misses, late, lines);
        GB_free(gb);
        GB_dealloc(gb);
        return misses || late || lines > 10;
    }
    tap(KEY_LEFT);
    assert(R(screen) == INTRO && !R(language));
    tap(KEY_RIGHT);
    tap(KEY_SELECT);
    assert(R(screen) == INTRO && !R(language));
    wait_frames(81);
    capture("stamp", 0);
    tap(KEY_START);
    assert(R(screen) == FRONT);
    menu();
    printf("%s maximum title objects per scanline=%u\n", argv[4], title_lines);
    assert(title_lines && title_lines <= 10);
    story();
    assert(!channel[0] && !channel[1] && channel[2] && !channel[3]);
    format();
    printf("%s frames=%u court=%u ticks=%u peak=%u misses=%u late=%u line=%u CH=%u/%u/%u/%u\n",
           argv[4], count, active, ticks, peak, misses, late, lines, channel[0], channel[1],
           channel[2], channel[3]);
    assert(channel[0] && channel[1] && channel[2] && channel[3]);
    GB_free(gb);
    GB_dealloc(gb);
    return misses || late || lines > 10;
}
