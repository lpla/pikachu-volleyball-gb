#ifndef TEST_RECORD_H
#define TEST_RECORD_H
#include "physics.h"
#include <stdio.h>
/* The 53 fields follow tests/oracle.mjs. Each tick records the ground flag, 15 ball
 * fields, 17 fields per player and input pair, the RNG state, voice and impact. No raw
 * struct dumps. */
static void dump_player(FILE *f, const Player *p, const Input *u) {
    fprintf(f, " %d %u %d %d %d %d %u %u %u %u %u %u %u %u %d %d %u", p->x, p->y, p->vy, p->dive,
            p->rest, p->swing, p->touch, p->state, p->frame, p->delay, p->bold, p->stand, p->ended,
            p->won, u->x, u->y, u->hit);
}
static void record(FILE *f,
                   uint8_t floor,
                   const Ball *b,
                   const Player *l,
                   const Player *r,
                   const Input *a,
                   const Input *c,
                   uint16_t seed,
                   uint8_t voice,
                   uint8_t impact) {
    fprintf(f, "%u %d %d %d %d %d %d %d %u %u %u %u %u %u %u %d", floor, b->x, b->vy, b->land,
            b->prev, b->older, b->fx, b->vx, b->y, b->py, b->oy, b->spin, b->rot, b->power,
            b->radius, b->fy);
    dump_player(f, l, a);
    dump_player(f, r, c);
    fprintf(f, " %u %u %u\n", seed, voice, impact);
}
#endif
