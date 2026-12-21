#ifndef SKY_H
#define SKY_H
#include <stdint.h>
void sky(uint8_t on) __critical;
void wind_step(void);
#endif
