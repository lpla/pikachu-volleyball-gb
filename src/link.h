#ifndef LINK_H
#define LINK_H
#include <stdint.h>
extern uint8_t link_role,link_status,pad2;
void link_begin(uint8_t role);
uint8_t exchange(uint8_t due);
void link_stop(void);
#endif
