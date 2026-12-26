#pragma once
#include <stdint.h>
#define LANGUAGE_BANK 64
#define LANGUAGE_COUNT 5
#define UI_FRAMES ((const uint8_t *)0x4000u)
#define UI_STAMP ((const uint8_t *)0x4f30u)
#define UI_STAMP_COLORS ((const uint8_t *)0x5170u)
#define UI_COMMON ((const uint8_t *)0x5194u)
#define UI_MENU ((const uint8_t *)0x5994u)
#define UI_SELECTED ((const uint8_t *)0x5afcu)
#define UI_SETTINGS ((const uint8_t *)0x5efcu)
#define UI_SETTINGS_COUNT ((const uint8_t *)0x6eecu)
#define UI_SETTINGS_MAP ((const uint8_t *)0x6eedu)
#define UI_CHOICES ((const uint8_t *)0x7055u)
#define UI_MESSAGES ((const uint8_t *)0x70d7u)
#define UI_ALPHABET ((const uint8_t *)0x713bu)
#define UI_BANNERS ((const uint8_t *)0x72cbu)
#define UI_BANNER_SPANS ((const uint8_t *)0x7dcbu)
#define UI_LINK_MAP ((const uint8_t *)0x7de1u)
#define UI_ACTIVE_MAP ((const uint8_t *)0x7f49u)
extern const uint8_t opening_map[360];
extern const uint8_t opening_attr[360];
extern const uint8_t front_attr[360];
extern const uint16_t logo_ramp[408];
extern const uint16_t settings_ramp[476];
extern const uint16_t intro_ramp[896];
extern const uint16_t front_ramp[544];
extern const uint8_t burst_oam[100];
extern const uint8_t settings_attr[360];
