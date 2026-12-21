#ifndef REMAINDERS_H
#define REMAINDERS_H

#include <stdint.h>

/* The SM83 has no divide instruction. A single SDCC 16-bit remainder
 * can cost over 2,500 T-cycles, and both players can need one in the
 * same tick. The original game uses the remainder, so replacing it
 * with a different probability distribution would change the AI.
 *
 * For divisors 3 and 5, both 256 and 16 leave remainder 1. Adding
 * the two bytes of n (at most 510), then adding the upper part of
 * that sum to its low nibble (at most 45), preserves both remainders.
 * tests/rules.c compares every possible input with ordinary division. */
static uint8_t fold_bytes(uint16_t n) {
    uint16_t sum = (n >> 8) + (uint8_t)n;
    return (uint8_t)((sum >> 4) + (sum & 15u));
}

static uint8_t mod3(uint16_t n) {
    static const uint8_t remainders[] = {0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0,
                                         1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1,
                                         2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0, 1, 2, 0};
    return remainders[fold_bytes(n)];
}

static uint8_t mod5(uint16_t n) {
    static const uint8_t remainders[] = {0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0,
                                         1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0, 1,
                                         2, 3, 4, 0, 1, 2, 3, 4, 0, 1, 2, 3, 4, 0};
    return remainders[fold_bytes(n)];
}

static uint8_t multiple_of_20(uint16_t n) {
    /* Divisible by 4 and 5. Take the random draw before the short circuit. */
    return !(n & 3u) && !mod5(n);
}
#endif
