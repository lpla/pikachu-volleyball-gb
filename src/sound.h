#ifndef SOUND_H
#define SOUND_H
#include <stdint.h>
extern volatile uint8_t music_enabled, audio_hold;
uint8_t audio_busy(void);
void init_audio(void);
void sample(uint8_t id) __critical;
void music(uint8_t enabled) __critical;
#endif
