#ifndef TEST_CARTRIDGE_H
#define TEST_CARTRIDGE_H

/* Link the test harness to the emulator. The linker may move variables between cartridge
 * builds. Resolve symbols from base.noi into read-only WRAM views. The continuous
 * rally fixture in sameboy.c uses separate writable access before the first tick. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "physics.h"
#include "probe.h"
#include "record.h"

/* Use the same ROM names to declare fields, find addresses and diagnose missing symbols in
 * both test runners. */
#ifndef EXTRA_WATCHED
#define EXTRA_WATCHED(X)
#endif
// clang-format off
#define WATCHED(X)                                                                         \
    X(left) X(right) X(in1) X(in2) X(ball) X(rng) X(on_floor) X(pad) X(cpu_mask)            \
    X(match_seed) X(server) X(paused) X(screen) X(score1) X(score2) X(hz) X(goal) X(ended) \
    X(audio) X(effects) X(wait_ticks) X(break_ticks) X(slow) X(cursor) X(play_mode) X(sound)           \
    X(voice_sound) X(link_status) X(beach_pending) X(language) X(shadow_OAM) EXTRA_WATCHED(X)
// clang-format on

#define FIELD(name) const uint8_t *name;
typedef struct {
    WATCHED(FIELD)
} Cartridge;
#undef FIELD

static Cartridge inspect_cartridge(const char *symbols, const uint8_t *ram) {
    Cartridge view = {0};
    FILE *map = fopen(symbols, "r");
    assert(map && ram);
    char line[256], name[120];
    unsigned addr;
    while (fgets(line, sizeof line, map)) {
        if (sscanf(line, "DEF _%119s %x", name, &addr) != 2 || addr < 0xc000 || addr >= 0xe000) {
            continue;
        }
#define BIND(key)                                                                                  \
    if (!strcmp(name, #key)) {                                                                     \
        view.key = ram + (addr - 0xc000);                                                          \
    }
        WATCHED(BIND)
#undef BIND
    }
    fclose(map);
#define CHECK(key) assert(view.key && "Missing symbol " #key);
    WATCHED(CHECK)
#undef CHECK
    return view;
}
#undef WATCHED

/* The last eight lines display pause controls and Link status. Inspect the
 * LCD output as well as VRAM. A fade can hide perfectly valid glyphs. */
static inline bool footer_visible(const uint32_t *pixels) {
    const uint32_t *row = pixels + 136 * 160;
    for (unsigned i = 1; i < 8 * 160; ++i) {
        if (row[i] != row[0]) {
            return true;
        }
    }
    return false;
}

/* The SM83 stores the low byte first. Read fields explicitly so host padding, alignment
 * and byte order cannot change the result. physics.c checks the sizes when building the
 * ROM. */
static uint16_t word_at(const uint8_t *p) {
    return p[0] | ((uint16_t)p[1] << 8);
}

static Player read_player(const uint8_t *p) {
    return (Player){.x = (int16_t)word_at(p),
                    .y = p[2],
                    .vy = (int8_t)p[3],
                    .dive = (int8_t)p[4],
                    .rest = (int8_t)p[5],
                    .swing = (int8_t)p[6],
                    .touch = p[7],
                    .state = p[8],
                    .frame = p[9],
                    .delay = p[10],
                    .bold = p[11],
                    .stand = p[12],
                    .ended = p[13],
                    .won = p[14]};
}
static Ball read_ball(const uint8_t *p) {
    return (Ball){.x = (int16_t)word_at(p),
                  .vy = (int16_t)word_at(p + 2),
                  .land = (int16_t)word_at(p + 4),
                  .prev = (int16_t)word_at(p + 6),
                  .older = (int16_t)word_at(p + 8),
                  .fx = (int16_t)word_at(p + 10),
                  .vx = (int8_t)p[12],
                  .y = p[13],
                  .py = p[14],
                  .oy = p[15],
                  .spin = p[16],
                  .rot = p[17],
                  .power = p[18],
                  .radius = p[19],
                  .fy = (int16_t)word_at(p + 20)};
}
static Input read_input(const uint8_t *p) {
    return (Input){(int8_t)p[0], (int8_t)p[1], p[2]};
}
static inline void record_step(FILE *out, const Cartridge *view, Input first, Input second) {
    Player p1 = read_player(view->left), p2 = read_player(view->right);
    Ball b = read_ball(view->ball);
    Input actual1 = read_input(view->in1), actual2 = read_input(view->in2);
    /* The first six values are stimuli. Everything else is output. In particular the
     * oracle computes its own CPU decisions. */
    fprintf(out, "T %d %d %d %d %d %d ", first.x, first.y, first.hit, second.x, second.y,
            second.hit);
    record(out, *view->on_floor, &b, &p1, &p2, &actual1, &actual2, word_at(view->rng),
           *view->voice_sound, *view->sound);
}
#endif
