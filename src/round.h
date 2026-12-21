#ifndef ROUND_H
#define ROUND_H
#include "physics.h"

/* The caller performs these actions outside step(), as in round() in pikavolley.js.
 * Drawing uses the impact radius before it shrinks. Include this header only where needed.
 * SDCC can emit a local copy of each inline function per translation unit even if it is
 * never called. */
static inline void advance_flash(void) {
    if (ball.radius) {
        ball.radius -= 2;
    }
}
static inline void declare_winner(uint8_t right_wins) {
    left.ended = right.ended = 1;
    left.won = !right_wins;
    right.won = right_wins;
}

#endif
