#ifndef SKY_H
#define SKY_H
#include <stdint.h>

/* The main loop may owe several scenery ticks after updating the score. */
extern uint8_t beach_pending;
void sky(uint8_t on) __critical;
void wind_step(void);
#endif
