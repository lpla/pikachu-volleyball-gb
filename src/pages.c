/* This code must stay in fixed ROM. The caller runs in bank 2, which
 * disappears from $4000 while we read a language bank or a title layer.
 * tools/pages.mjs describes the layout and checks every assembled page. */
#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/hblankcpy.h>
#include <string.h>
#include "front.h"
#include "game.h"
#include "modes.h"
#include "language.h"
#include "video.h"
#include "sound.h"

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

/* The LCD is scanning a black screen with sprites disabled. That gives
 * the stack copier a full HBlank on every line. Only use it with the
 * audio stream stopped. It masks interrupts for one line per tile. */
static void upload(uint16_t address, const uint8_t *tiles, uint8_t count) {
    __critical {
        hblank_copy_destination = (uint8_t *)address;
        hblank_copy_vram(tiles, count);
    }
}

void load_labels(uint8_t show_menu) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    upload(0x8800, UI_COMMON, 64);
    if (show_menu) {
        held &= joypad();
    }
    upload(0x8c00, UI_COMMON + 64 * 16, 64);
    if (show_menu) {
        held &= joypad();
        field_rows(0, 18, UI_MENU);
        held &= joypad();
    }
    SWITCH_ROM(previous);
}

void menu_screen(uint8_t link) {
    SWITCH_ROM(UI_BANK);
    uint8_t count = *UI_SETTINGS_COUNT;
    /* Signed tile IDs 128..255 continue at $8800, below IDs 0..127. */
    /* A quick language change can still have a cursor sound playing.
     * Keep TIMA running until its final packet. Title loads always start
     * with the mixer stopped and can use the full HBlank copier. */
    uint16_t address = 0x9000;
    const uint8_t *tiles = UI_SETTINGS;
    while (count) {
        uint8_t n = count > 64 ? 64 : count;
        if (audio_busy()) {
            write_blocks((uint8_t *)address, tiles, n * 2);
        } else {
            upload(address, tiles, n);
        }
        tiles += (uint16_t)n * 16;
        address += (uint16_t)n * 16;
        if (address == 0x9800) {
            address = 0x8800;
        }
        count -= n;
    }
    const uint8_t *map = UI_SETTINGS_MAP;
    if (link) {
        map = UI_LINK_MAP;
    }
    field_rows(0, 18, map);
    SWITCH_ROM(1);
}

/* A cursor move has to beat scanline 64. The title sprites shorten
 * HBlank on the preceding lines, ruling out the full-tile stack copier.
 * Copy eight bytes per HBlank instead. The stores and pointer increments
 * take 156 T-cycles through the last store. Even seven sprites at 11 dots
 * each leave 204 - 77 + 80 = 207 dots before the next pixel transfer.
 * As with GBDK's copier, only the HBlank interrupt can wake HALT and IME
 * stays off. The destination is eight-byte aligned for INC E. */
// clang-format off
static void copy_label(uint8_t *dest, const uint8_t *source) __sdcccall(0) __naked {
    (void)dest;
    (void)source;
    __asm
        push bc
        ldhl sp,#4
        ld a,(hl+)
        ld e,a
        ld a,(hl+)
        ld d,a
        ld a,(hl+)
        ld h,(hl)
        ld l,a
        ld b,#32
label_half:
        xor a
        ldh (_IF_REG),a
        halt
        nop
        .rept 7
            ld a,(hl+)
            ld (de),a
            inc e
        .endm
        ld a,(hl+)
        ld (de),a
        inc de
        dec b
        jr nz,label_half
        pop bc
        ret
    __endasm;
}
// clang-format on

/* tools/sides.mjs packs two maps just after the standard 10 x 2 map.
 * A direction change touches only these two short rows. */
static void side_map(void) {
    const uint8_t *map = UI_ACTIVE_MAP + 20 + (human_right ? 2 * SIDE_COLUMNS : 0);
    write_pairs((uint8_t *)(0x9900u + SIDE_X), map, SIDE_COLUMNS / 2);
    write_pairs((uint8_t *)(0x9920u + SIDE_X), map + SIDE_COLUMNS, SIDE_COLUMNS / 2);
}

void side_tiles(void) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    side_map();
    SWITCH_ROM(previous);
}

/* Four quiet labels stay resident. The selected label has one shared
 * slot, flanked by the same two arrow tiles in each row. */
void choice_tiles(uint8_t row, uint8_t selected) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    uint8_t y = 8 + row * 2;
    if (selected) {
        const uint8_t *src = UI_SELECTED + ((uint16_t)row << 8);
        if (LCDC_REG & LCDCF_OBJON) {
            __critical {
                uint8_t saved = IE_REG;
                IE_REG = LCD_IFLAG;
                STAT_REG = STATF_MODE00;
                copy_label((uint8_t *)(0x8000u + TITLE_ACTIVE_TILE * 16u), src);
                STAT_REG = 0;
                IF_REG = 0;
                IE_REG = saved;
            }
        } else {
            upload(0x8000u + TITLE_ACTIVE_TILE * 16u, src, 16);
        }
    }
    if (row == PLAY_SOLO) {
        if (selected) {
            side_map();
        } else {
            write_pairs((uint8_t *)(0x9900u + SIDE_X), UI_MENU + 160 + SIDE_X, SIDE_COLUMNS / 2);
            write_pairs((uint8_t *)(0x9920u + SIDE_X), UI_MENU + 180 + SIDE_X, SIDE_COLUMNS / 2);
        }
        SWITCH_ROM(previous);
        return;
    }
    for (uint8_t i = 0; i < 2; ++i) {
        const uint8_t *map = selected ? UI_ACTIVE_MAP + 10 * i : UI_MENU + (y + i) * 20 + 5;
        write_pairs((uint8_t *)(0x9805u + (uint16_t)(y + i) * 32u), map, 5);
    }
    SWITCH_ROM(previous);
}

/* Read all three descriptors while the language bank is mapped. The
 * converter stores each layer in LCD order so we can stream from ROM. */
typedef struct {
    uint8_t bank;
    const uint8_t *pixels;
} Layer;
static struct {
    Layer mosaic, logo, burst;
} picture;
static uint8_t *hidden;

/* The burst occupies lines 0..55. Sprite fetches steal time from HBlank,
 * so wait for the first sprite-free line. Sleep with IME off so the court
 * scroll handler never runs. Neither title transfer starts during audio. */
static void wait_for_burst(void) {
    uint8_t saved = IE_REG;
    IE_REG = LCD_IFLAG;
    LYC_REG = 56;
    STAT_REG = STATF_LYC;
    IF_REG = 0;
    // clang-format off
    __asm
        halt
        nop
    __endasm;
    // clang-format on
    STAT_REG = 0;
    IF_REG = 0;
    IE_REG = saved;
}

/* Split the 25-tile mosaic between the two refreshes. The first loads
 * 52 + 12 tiles into the hidden page. The second loads the remaining
 * 13 there, then replaces the 50 sprite tiles below the scan beam. */
enum { FIRST_PART = 12 };
void prepare_page(uint16_t page) {
    uint8_t previous = CURRENT_BANK;
    SWITCH_ROM(UI_BANK);
    memcpy(&picture, UI_FRAMES + page * sizeof(picture), sizeof(picture));
    if (!(LCDC_REG & LCDCF_OBJON)) {
        SWITCH_ROM(picture.mosaic.bank);
        upload(0x9000, picture.mosaic.pixels, MOSAIC_TILES);
        SWITCH_ROM(picture.logo.bank);
        upload(0x9000u + MOSAIC_TILES * 16u, picture.logo.pixels, LOGO_TILES);
    } else {
        hidden = (uint8_t *)((LCDC_REG & LCDCF_BG8000) ? 0x9000 : 0x8000);
        __critical {
            wait_for_burst();
            SWITCH_ROM(picture.logo.bank);
            hblank_copy_destination = hidden + MOSAIC_TILES * 16;
            hblank_copy_vram(picture.logo.pixels, LOGO_TILES);
            SWITCH_ROM(picture.mosaic.bank);
            hblank_copy_destination = hidden;
            hblank_copy_vram(picture.mosaic.pixels, FIRST_PART);
        }
    }
    SWITCH_ROM(previous);
}

void finish_page(void) {
    uint8_t previous = CURRENT_BANK;
    if (!(LCDC_REG & LCDCF_OBJON)) {
        SWITCH_ROM(picture.burst.bank);
        upload(0x8000u + BURST_TILE * 16u, picture.burst.pixels, BURST_TILES);
    } else {
        __critical {
            wait_for_burst();
            SWITCH_ROM(picture.mosaic.bank);
            hblank_copy_destination = hidden + FIRST_PART * 16;
            hblank_copy_vram(picture.mosaic.pixels + FIRST_PART * 16, MOSAIC_TILES - FIRST_PART);
            SWITCH_ROM(picture.burst.bank);
            hblank_copy_destination = (uint8_t *)(0x8000u + BURST_TILE * 16);
            hblank_copy_vram(picture.burst.pixels, BURST_TILES);
        }
    }
    SWITCH_ROM(previous);
}
