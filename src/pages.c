/* Title streaming must run in fixed ROM. Switching away from bank 2 in front.c would
 * replace the instructions being executed. Each 2048-byte page contains 126 × 16 = 2016
 * bytes of patterns. Eight whole pages fit in a bank, so a transfer never crosses $8000.
 * See tools/opening.mjs for the tile order. */
#include <gb/gb.h>
#include <gb/hblankcpy.h>
#include "front.h"

void load_page(uint16_t page, uint8_t destination) {
    uint8_t previous = CURRENT_BANK;
    const uint8_t *p = (const uint8_t *)(0x4000u + ((page & 7u) << 11));
    uint8_t bank = 64 + (page >> 3);
    SWITCH_ROM(bank);
    if (destination == LOAD_INITIAL) {
        set_bkg_data(0, DYNAMIC_TILES, p);
    } else {
        /* GBDK times the copy to the intervals when the LCD permits VRAM writes.
         * Interrupts stay masked, so front_frame waits for sound to finish first. */
        __critical {
            hblank_copy_destination = (uint8_t *)(destination == LOAD_9000 ? 0x9000 : 0x8000);
            hblank_copy_vram(p, DYNAMIC_TILES);
        }
    }
    SWITCH_ROM(previous);
}
