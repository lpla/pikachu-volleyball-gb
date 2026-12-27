#pragma bank 3
#include <gb/gb.h>
#include <gb/cgb.h>
#include "video.h"
#include "fades.inc"
#include "modes.h"
#include "stage-light.inc"

/* 17 fade levels from black (0) to full color (16). Each CGB level spans eight background
 * and five object palettes. On DMG each pair of bits maps one color to a shade. Object
 * color 0 is always transparent. Several fade levels can therefore share the same shade
 * mapping. */
static void apply_light(uint8_t level) {
    if (_cpu == CGB_TYPE) {
        const uint16_t *p =
            beach_id ? evening[beach_id - 1] + (uint16_t)level * 52 : court_light[level];
        fade_colors(BG_INDEX, 32, p);
        fade_colors(OBJ_INDEX, 20, p + 32);
    } else {
        static const uint8_t grey[17] = {0xff, 0xff, 0xff, 0xfe, 0xfe, 0xfe, 0xfa, 0xfa, 0xf9,
                                         0xf9, 0xf9, 0xe9, 0xe9, 0xe4, 0xe4, 0xe4, 0xe4};
        static const uint8_t ink[17] = {0xfc, 0xfc, 0xfc, 0xfc, 0xfc, 0xfc, 0xf8, 0xf8, 0xf4,
                                        0xf4, 0xf4, 0xe4, 0xe4, 0xe0, 0xe0, 0xe0, 0xe0};
        BGP_REG = grey[level];
        OBP0_REG = OBP1_REG = ink[level];
    }
}

/* The match can stop while a fade has mapped every color to black.
 * Keep the last level chosen by the game separate from the temporary
 * palette used to read the pause controls or a lost-link message. */
static uint8_t court_level;

void light(uint8_t level) BANKED {
    court_level = level;
    apply_light(level);
}

void message_light(uint8_t visible) BANKED {
    if (court_level < 16) {
        apply_light(visible ? 16 : court_level);
    }
}
