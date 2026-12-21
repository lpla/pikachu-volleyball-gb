#ifndef TEST_KEYS_H
#define TEST_KEYS_H
/* Button mask order for GB_set_key_mask. This differs from the multiplexed hardware P1
 * register. The scripts only send these keys. */
enum {
    KEY_RIGHT = 1,
    KEY_LEFT = 2,
    KEY_UP = 4,
    KEY_DOWN = 8,
    KEY_A = 16,
    KEY_B = 32,
    KEY_SELECT = 64,
    KEY_START = 128
};
#endif
