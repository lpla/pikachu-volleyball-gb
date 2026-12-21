/* Title animation uses the two LCD tile addressing modes as page buffers.
 * The option labels, subtitle and credits live in the shared $8800 range.
 * Per-frame work is confined to the menu. */
#pragma bank 2
#include <gb/gb.h>
#include <gb/cgb.h>
#include <gb/metasprites.h>
#include "front.h"
#include "link.h"
#include "sound.h"
#include "physics.h"
#include "sky.h"
#include "opening.h"
#include "opening.inc"
extern volatile uint8_t probe;
extern uint8_t screen, edge, play_mode, goal, hz, audio, paused;
extern uint16_t idle;
uint8_t transition;
static uint8_t pending_page,anim,kind,side,dim,from_options;
static uint16_t picture;
static uint32_t clock_phase;
static const uint8_t grey[17]={0xff,0xff,0xff,0xfe,0xfe,0xfe,0xfa,0xfa,0xf9,0xf9,0xf9,0xe9,0xe9,0xe4,0xe4,0xe4,0xe4};
static void shade(uint8_t level,uint8_t logo){
    if(dim==level)return;
    dim=level;
    if(_cpu==CGB_TYPE) {
        if(logo)set_bkg_palette(0,6,logo_ramp+(uint16_t)level*24u);
        else if(screen==FADE&&from_options)set_bkg_palette(0,7,settings_ramp+(uint16_t)level*28);
        else set_bkg_palette(0,8,front_ramp+((uint16_t)level<<5));
    }
    else BGP_REG=grey[level];
}
static void reset_display(void){
    DISPLAY_OFF;
    LCDC_REG=0x41;
    sky(0);
    hide_sprites_range(0,40);
    dim=255;
    BGP_REG=0xe4;
    pending_page=0;
    clock_phase=0;
}
void boot_screen(void) BANKED {
    probe=0x70;
    link_stop();music(0);paused=0;
    screen=INTRO;anim=0;
    reset_display();
    uint8_t base[16];
    for(uint8_t i=0;i<16;i++)base[i]=255;
    set_bkg_data(0,1,base);
    fill_bkg_rect(0,0,20,18,0);
    if(_cpu==CGB_TYPE){VBK_REG=1;fill_bkg_rect(0,0,20,18,0);VBK_REG=0;}
    set_bkg_data(1,36,mark_tiles);
    for(uint8_t i=0;i<36;i++)set_bkg_tile_xy(7+i%6,6+i/6,1+i);
    if(_cpu==CGB_TYPE)set_bkg_attributes(7,6,6,6,mark_colors);
    shade(0,1);DISPLAY_ON;
    probe=0x60;
}
static void choice(void){
    if(side){
        set_bkg_tiles(5,9,10,4,second_map);
        if(_cpu==CGB_TYPE)set_bkg_attributes(5,9,10,4,second_attr);
    }else{
        for(uint8_t n=0;n<4;n++){
            uint16_t k=185+20*n;
            set_bkg_tiles(5,9+n,10,1,front_map+k);
            if(_cpu==CGB_TYPE)set_bkg_attributes(5,9+n,10,1,front_attr+k);
        }
    }
}
static void ready(void){
    idle=0;side=(play_mode==2||play_mode==3);
    screen=FRONT;
    probe=0x62;
}
static void title(uint8_t skip){
    reset_display();
    picture=skip?72:0;
    set_bkg_data(128,SHARED_TILES,common_tiles);
    load_page(picture,0);
    if(_cpu==CGB_TYPE)set_bkg_attributes(0,0,20,18,skip?front_attr:opening_attr);
    set_bkg_tiles(0,0,20,18,skip?front_map:opening_map);
    shade(skip?16:0,0);
    if(skip){ready();if(side)choice();}
    else {screen=OPENING;probe=0x61;}
    DISPLAY_ON;
}
void fade_select(uint8_t mask) BANKED {
    kind=mask;anim=0;clock_phase=0;
    pending_page=0;
    from_options=(screen==MENU);dim=16;
    screen=FADE;
    if(audio<2&&mask!=3)sample(S_PIKACHU);
    probe=0x73;
}
static void turn_page(void){
    if(pending_page){
        LCDC_REG^=LCDCF_BG8000;
        pending_page=0;
        if(screen==OPENING&&picture<=55){
            if(_cpu==CGB_TYPE)set_bkg_palette(0,4,intro_ramp+(picture<<4));
            else if(picture<=25)shade((picture*16u)/25u,0);
        }
    }
}
void front_frame(void) BANKED {
    turn_page();
    if(screen!=FADE&&(edge&J_SELECT)){
        transition=1;
        return;
    }
    if(screen==INTRO||screen==OPENING){
        if(edge&(J_START|J_A|J_B)){title(1);return;}
    }
    if(screen==FRONT){
        if(edge&J_B){transition=1;return;}
        if(edge&(J_UP|J_DOWN)){
            uint8_t next=!!(edge&J_DOWN);
            idle=0;
            if(side!=next){
                side=next;
                play_mode=side?2:0;
                choice();
                if(audio<2)sample(S_PI);
                return;
            }
        }
        if(edge&(J_START|J_A)){
            if(side){transition=1;return;}
            fade_select(play_mode==1?1:2);return;
        }
        if(++idle>=538){fade_select(3);return;}
    }
    clock_phase+=109725UL;
    if(clock_phase<262144UL)return;
    clock_phase-=262144UL;
    if(screen==FADE){
        ++anim;
        if(anim<=15){
            shade(16-anim,0);
        }
        if(anim==16)shade(0,0);
        if(anim>=30)transition=kind+2;
        return;
    }
    if(screen==INTRO){
        if(++anim>=165){title(0);return;}
        if(anim<=25)shade((anim*16u)/25u,1);
        else if(anim>=100&&anim<=124)shade(((124-anim)*16u)/25u,1);
        return;
    }
    if(audio_busy())return;
    if(++picture==432)picture=72;
    if(screen==OPENING){
        if(picture==72){title(1);return;}
    }
    load_page(picture,(LCDC_REG&LCDCF_BG8000)?1:2);
    pending_page=1;
}
