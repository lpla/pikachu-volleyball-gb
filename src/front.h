#ifndef FRONT_H
#define FRONT_H

/* tools/opening.mjs packs the four 8 x 2 labels at the end of the
 * shared VRAM page, immediately after the two 1 x 2 arrows. */
enum { SIDE_COLUMNS = 14, SIDE_X = (20 - SIDE_COLUMNS) / 2 };
enum { PLAY_SOLO, PLAY_LINK, PLAY_STORY, SETTINGS, TITLE_ROWS };
enum {
    TITLE_LABEL_TILE = 256 - TITLE_ROWS * 16,
    TITLE_ARROW_TILE = TITLE_LABEL_TILE - 4,
    TITLE_ACTIVE_TILE = TITLE_ARROW_TILE - 16
};

#ifdef __SDCC
#include <gb/gb.h>

/* The title runs in bank 2. A request returns control to fixed ROM so loading the next
 * screen can safely switch banks. */
enum { NO_REQUEST, OPEN_OPTIONS, OPEN_LINK, START_WITH_MASK };
extern uint8_t transition;
void hide_menu(uint8_t link) BANKED;
void reveal_menu(void) BANKED;
void boot_screen(void) BANKED;
void front_frame(void) BANKED;
void return_to_title(void) BANKED;
void fade_select(uint8_t mask) BANKED;
#endif

/* Both LCDC addressing modes share the labels at $8800. Objects always
 * use $8000 and 8×16 pairs must start on an even tile, leaving ID 77 free. */
enum { FIRST_MENU_PAGE = 72, OPENING_PAGES = 432 };
enum { MOSAIC_TILES = 25, LOGO_TILES = 52, BACKDROP_TILES = MOSAIC_TILES + LOGO_TILES };
enum { BURST_TILE = 78, BURST_TILES = 50 };
#ifdef __SDCC
void prepare_page(uint16_t page);
void finish_page(void);
#endif

#endif
