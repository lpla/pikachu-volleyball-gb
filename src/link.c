#include <gb/gb.h>
#include "link.h"

/* J1 supplies the clock. Each side latches its next input after an exchange,
 * so the same command pair is simulated even when the LCDs are out of phase.
 * No interrupt or link clock is required to exit on a disconnected unit. */
extern uint8_t hz,goal,pad,held,pending;
uint8_t link_role,link_status,pad2;
static uint8_t outgoing,timeout,handshake_delay;
static void listen(uint8_t b){
    SB_REG=b;
    SC_REG=0x80;
}
static uint8_t send(uint8_t b) {
    SB_REG=b;
    SC_REG=0x81;
    while(SC_REG&0x80){}   /* internal clock, also completes without a cable */
    return SB_REG;
}
void link_stop(void){
    SC_REG=link_status=link_role=0;
}
void link_begin(uint8_t role){
    link_role=role;link_status=1;
    outgoing=0x40;timeout=0;handshake_delay=5;
    SC_REG=0;
    if(role==2) listen(0x5a);
}
static uint8_t offer(void){
    if(link_role==1){
        if(handshake_delay){--handshake_delay;return 0;}
        handshake_delay=4;
        if(link_status==1) {
            uint8_t frame=0xd0 | (hz==20?0:hz==25?4:8) | (goal==0?0:goal==5?1:goal==10?2:3);
            if(send(frame)==0x5a)link_status=2;
            return 0;
        }
        if(send(0xc3)!=0xa6){link_status=1;return 0;}
    } else {
        if(SC_REG&0x80){
            if(++timeout==120){listen(link_status==1?0x5a:0xa6);timeout=0;}
            return 0;
        }
        timeout=0;
        uint8_t b=SB_REG;
        if((b&0xf0)==0xd0&&(b&12)!=12){
            hz=20+5*((b>>2)&3);goal=5*(b&3);
            link_status=2;listen(0xa6);return 0;
        }
        if(link_status!=2||b!=0xc3){link_status=1;listen(0x5a);return 0;}
        listen(outgoing);
    }
    link_status=3;timeout=0;pending=0;
    return 2;
}

static uint8_t unpack(uint8_t b){
    uint8_t v=b&15;
    if(b&16)v|=J_B;
    if(b&32)v|=J_START;
    return v;
}
/* Returns 2 on connection, 1 for a pair of commands, 0 while waiting, 3 on loss. */
uint8_t exchange(uint8_t due){
    uint8_t received;
    if(link_status<3)return offer();
    if(link_status>3)return 0;
    if(++timeout>=90){link_status=4;SC_REG=0;return 3;}
    if(link_role==1){
        if(!due)return 0;
        received=send(outgoing);
    }else{
        if(SC_REG&0x80)return 0;
        received=SB_REG;
    }
    if((received&0xc0)!=0x40){
        if(link_role==2)listen(outgoing);
        return 0;
    }
    timeout=0;
    pad=unpack(link_role==1?outgoing:received);
    pad2=unpack(link_role==1?received:outgoing);
    outgoing=0x40 | (held&15);
    if((held|pending)&(J_UP|J_A))outgoing|=J_UP;
    if(pending&J_B)outgoing|=16;
    if(pending&J_START)outgoing|=32;
    pending=0;
    if(link_role==2)listen(outgoing);
    return 1;
}
