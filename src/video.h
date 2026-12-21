#ifndef VIDEO_H
#define VIDEO_H
#include <stdint.h>
#include <gb/gb.h>
void light(uint8_t l) BANKED;
void beach_step(void);
void no_points(void);
void menu_screen(void);
void field_screen(uint8_t target);
void banner(uint8_t id);
void points(uint8_t side,uint8_t score);
void footer(uint8_t id);
void text_at(uint8_t x,uint8_t y,const char *s);
void draw(void);
#endif
