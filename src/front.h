#ifndef FRONT_H
#define FRONT_H
#include <gb/gb.h>
void boot_screen(void) BANKED;
void front_frame(void) BANKED;
void fade_select(uint8_t kind) BANKED;
void load_page(uint16_t page,uint8_t dest);
void options_screen(void);
void start_match(uint8_t mask);
enum { MENU,MATCH,INTRO,OPENING,FRONT,FADE };
#endif
