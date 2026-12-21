/* This code must stay in fixed ROM. The caller runs in bank 2, which
 * disappears from $4000 while we read a language bank or a title layer.
 * tools/pages.mjs describes the layout and checks every assembled page. */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/hblankcpy.h>
#include <string.h>
#include "front.h"
#include "language.h"

uint8_t language = 0;
void change_language(uint8_t forward) {
    if (forward) {
        language = language == LANGUAGE_COUNT - 1 ? 0 : language + 1;
    } else {
        language = language == 0 ? LANGUAGE_COUNT - 1 : language - 1;
    }
}

void load_mark(void) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    set_bkg_data(1, 36, UI_STAMP);
    if (_cpu == CGB_TYPE) {
        set_bkg_attributes(7, 6, 6, 6, UI_STAMP_COLORS);
    }
    SWITCH_ROM(previous);
}

void load_labels(uint8_t show_menu) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    set_bkg_data(128, 128, UI_COMMON);
    if (show_menu) {
        set_bkg_tiles(0, 0, 20, 18, UI_MENU);
    }
    SWITCH_ROM(previous);
}

/* Draw the same 10 by 4 region from a 20-column screen or a compact patch.
 * An audio interrupt between the STAT check and the VRAM write can lose
 * a tile if the LCD enters mode 3. Mask interrupts one row at a time. */
void choice_tiles(uint8_t second) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    for (uint8_t row = 0; row < 4; ++row) {
        uint8_t y = 9 + row;
        const uint8_t *tiles = second ? UI_PAIR + row * 10 : UI_MENU + y * 20 + 5;
        __critical {
            set_bkg_tiles(5, y, 10, 1, tiles);
        }
    }
    SWITCH_ROM(previous);
}

/* One refresh assembles the three layers in WRAM. A later refresh streams
 * them to hidden VRAM. Doing both in one refresh would overrun VBlank.
 * The match never calls this decoder. */
static uint8_t patterns[DYNAMIC_TILES * 16];
static uint8_t *out;
static const uint8_t *list;

// clang-format off
static void gather(uint8_t count) __naked {
    (void)count;
    __asm
        ; SDCC passes the number of patterns in A. BC walks the list of
        ; little-endian addresses. HL appends tiles to the page in WRAM.
        ld hl,#_list
        ld c,(hl)
        inc hl
        ld b,(hl)
        ld hl,#_out
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld l,e
        ld h,d
gather_tile:
        push af
        ld a,(bc)
        inc bc
        ld e,a
        ld a,(bc)
        inc bc
        ld d,a
        ; Every source tile is 16-byte aligned. Incrementing just E is
        ; safe even for the tile at $7ff0. DE is replaced at the next tile.
        .rept 15
            ld a,(de)
            ld (hl+),a
            inc e
        .endm
        ld a,(de)
        ld (hl+),a
        pop af
        dec a
        jr nz,gather_tile
        ld a,l
        ld (_out),a
        ld a,h
        ld (_out+1),a
        ret
    __endasm;
}
// clang-format on

/* A descriptor holds the bank number followed by a 16-bit list address.
 * Copy all nine bytes before switching out the language bank. */
void prepare_page(uint16_t page) {
    static const uint8_t counts[] = {25, 49, 52};
    uint8_t descriptors[9];
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    memcpy(descriptors, UI_FRAMES + page * 9u, sizeof(descriptors));
    out = patterns;
    for (uint8_t i = 0; i < 3; ++i) {
        const uint8_t *entry = descriptors + i * 3;
        SWITCH_ROM(entry[0]);
        list = (const uint8_t *)((uint16_t)entry[1] | (uint16_t)entry[2] << 8);
        gather(counts[i]);
    }
    SWITCH_ROM(previous);
}

void upload_page(uint8_t destination) {
    if (destination == LOAD_INITIAL) {
        set_bkg_data(0, DYNAMIC_TILES, patterns);
    } else {
        /* Interrupts stay masked, so front_frame waits for sound to finish first. */
        __critical {
            hblank_copy_destination = (uint8_t *)(destination == LOAD_9000 ? 0x9000 : 0x8000);
            hblank_copy_vram(patterns, DYNAMIC_TILES);
        }
    }
}
