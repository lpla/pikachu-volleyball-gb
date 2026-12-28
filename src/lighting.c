#pragma bank 3
#include <gb/gb.h>
#include <gb/cgb.h>
#include <stddef.h>
#include <string.h>
#include "video.h"
#include "fades.inc"
#include "modes.h"
#include "stage-light.inc"

static uint8_t court_level;
Fade fade;
/* The fixed-bank copier below uses these offsets directly. */
_Static_assert(offsetof(Fade, backgrounds) == 2 && offsetof(Fade, bg) == 4 &&
                   offsetof(Fade, obj) == 68,
               "Update copy_colors for the new fade layout");

/* Each CGB level spans eight background and five object palettes. */
static void color_light(uint8_t level) BANKED {
    const uint16_t *p =
        beach_id ? evening[beach_id - 1] + (uint16_t)level * 52 : court_light[level];
    if (!(LCDC_REG & LCDCF_ON)) {
        set_bkg_palette(0, 8, p);
        set_sprite_palette(0, 5, p + 32);
        return;
    }
    /* The last step between points coincides with OAM DMA. Zero all
     * colors directly rather than reading a block of 104 zero bytes. */
    if (!level) {
        fade.backgrounds = 0;
        queue_fade();
        return;
    }
    fade.backgrounds = 8;
    fade.objects = 5;
    memcpy(fade.bg, p, sizeof(fade.bg));
    memcpy(fade.obj, p + 32, sizeof(fade.obj));
    queue_fade();
}

/* DMG has fewer shades than fade levels. Two bits map a color to a
 * shade. Object color 0 is transparent. Skip redundant changes. */
static void apply_light(uint8_t level) NONBANKED {
    if (_cpu == CGB_TYPE) {
        color_light(level);
        return;
    }
    uint8_t grey = fade_grey[level];
    if (!(LCDC_REG & LCDCF_ON)) {
        BGP_REG = grey;
        OBP0_REG = OBP1_REG = fade_ink[level];
    } else if (BGP_REG != grey) {
        /* On court each distinct BGP has one matching object mapping.
         * All three registers change together, including on resume. */
        fade.grey = grey;
        fade.ink = fade_ink[level];
        queue_fade();
    }
}

void light(uint8_t level) NONBANKED {
    court_level = level;
    apply_light(level);
}

/* Pausing before the first serve temporarily lights an entirely black
 * court. Restore black in the same VBlank as removing the controls.
 * A late Link packet or a partially lit court uses the normal queue. */
void message_light(uint8_t visible) NONBANKED {
    if (court_level == 16) {
        return;
    }
    if (!visible && !court_level) {
        uint8_t cleared;
        __critical {
            uint8_t line = LY_REG;
            cleared = line >= 144 && line <= 149;
            if (cleared) {
                black_screen();
            }
        }
        if (cleared) {
            return;
        }
    }
    apply_light(visible ? 16 : court_level);
}

/* Keep code that runs in VBlank in fixed ROM. The score starts at line 0
 * and must see a complete palette. An unrolled palette takes 144 T-cycles
 * including the loop branch. All 13 fit in 1,872 of the 4,560 available,
 * excluding setup, DMA and any interrupts.
 *
 * Play a due PCM packet between groups, but leave the longer mix for
 * the timer interrupt after the last group. See play_due_wave in sound.c.
 * All screens use 4..8 background palettes. Split them after four and
 * check again before the five court object palettes. If fewer than two
 * full VBlank lines remain, finish court objects in safe pairs. The
 * title uses one object palette and needs it ready on line 0. */
// clang-format off
static void copy_colors(void) NONBANKED __naked {
    __asm
        ld hl,#(_fade+2)
        ld a,(hl+)
        sub #4
        ld e,a
        ld a,(hl+)
        ld d,a
        ld a,#0x80
        ldh (_BCPS_REG),a
        ld c,#0x69
        ld b,#4
        call palette_group
        ldh a,(_IF_REG)
        and #4
        call nz,_play_due_wave
        ld a,e
        or a
        jr z,object_colors
        ld b,a
        call palette_group
object_colors:
        ld a,d
        or a
        ret z
        ld hl,#(_fade+68)
        ld b,d
        ld a,#0x80
        ldh (_OCPS_REG),a
        ld c,#0x6b
        ld a,b
        dec a
        jr z,palette_group
        ldh a,(_IF_REG)
        and #4
        call nz,_play_due_wave
        ldh a,(_LY_REG)
        sub #144
        cp #8
        jr nc,slow_group
palette_group:
        .rept 8
            ld a,(hl+)
            ldh (c),a
        .endm
        dec b
        jr nz,palette_group
        ret
slow_group:
        sla b
        sla b
palette_pair:
        ldh a,(_STAT_REG)
        and #2
        jr nz,palette_pair
        ld a,(hl+)
        ldh (c),a
        ld a,(hl+)
        ldh (c),a
        dec b
        jr nz,palette_pair
        ret
    __endasm;
}
// clang-format on

static void present_light(void) NONBANKED {
    if (_cpu != CGB_TYPE) {
        BGP_REG = fade.grey;
        OBP0_REG = OBP1_REG = fade.ink;
    } else {
        /* A timer request may already be waiting behind OAM DMA. */
        // clang-format off
        __asm
            ldh a,(_IF_REG)
            and #4
            call nz,_play_due_wave
        __endasm;
        // clang-format on
        if (!fade.backgrounds) {
            black_screen();
        } else {
            copy_colors();
        }
    }
    /* Let a waiting timer deliver its packet as soon as the visible
     * registers are ready. Keep the handler list update atomic. */
    // clang-format off
    __asm
        ei
        nop
        di
    __endasm;
    // clang-format on
    remove_VBL(present_light);
}

/* At most one fade is requested per refresh. Nothing runs in a steady
 * rally. Register only after the staging buffer is complete. */
void queue_fade(void) NONBANKED {
    __critical {
        add_VBL(present_light);
    }
}
