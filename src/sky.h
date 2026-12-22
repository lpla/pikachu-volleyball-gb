#ifndef SKY_H
#define SKY_H
#include <stdint.h>

/* The LCD interrupt reads visible_banner to keep banners still on lines 32..55. Only the main
 * loop touches beach_pending, the number of scenery ticks the renderer still owes. */
extern volatile uint8_t visible_banner;
extern uint8_t beach_pending;
void sky(uint8_t on) __critical;
void wind_step(void);
#endif
