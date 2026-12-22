#ifndef SOUND_H
#define SOUND_H
#include <stdint.h>
/* wave_isr subtracts one. OFF wraps to $ff, PCM becomes zero and the arrangements stay positive. */
enum { TRACK_OFF = 0, TRACK_PCM = 1, TRACK_GB = 2 };
uint8_t audio_busy(void);
void init_audio(void);
void sample(uint8_t id) __critical;
void hold_audio(uint8_t hold) __critical;
void music(uint8_t track) __critical;
#endif
