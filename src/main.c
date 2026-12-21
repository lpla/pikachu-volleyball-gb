#include <gb/gb.h>
#include "physics.h"
#include "sound.h"
#include "video.h"
#include "link.h"
#include "sky.h"
#include "front.h"
#include <gb/hblankcpy.h>
extern uint8_t transition;

/* Stable test interface for the SameBoy write callback. No busy waits
 * or host-specific debug commands in the cartridge's inner loop. */
volatile uint8_t AT(0xcf00) probe;
uint8_t play_mode, goal, hz, audio, cursor, screen, paused;
uint8_t score1,score2,server,wait_ticks,slow,ended,finish,break_ticks;
uint8_t held, edge, pending, last, pad, match_id;
uint16_t idle, match_seed;
static uint32_t phase,rate;
static uint8_t hud_dirty;
#define title_screen boot_screen
void load_page(uint16_t page,uint8_t dest){
    uint8_t previous=CURRENT_BANK;
    const uint8_t *p=(const uint8_t *)(0x4000u+((page&7u)<<11));
    uint8_t bank=64+(page>>3);
    SWITCH_ROM(bank);
    if(!dest)set_bkg_data(0,126,p);
    else {
        __critical {
            hblank_copy_destination=(uint8_t *)(dest==1?0x9000:0x8000);
            hblank_copy_vram(p,126);
        }
    }
    SWITCH_ROM(previous);
}
static void update_options(void){
    for(uint8_t j=0;j<4;j++)text_at(1,2*j+9,j==cursor?">":" ");
    text_at(11,9,play_mode==0?"1P IZQ ":play_mode==1?"1P DER ":play_mode==2?"LINK J1":play_mode==3?"LINK J2":"DEMO   ");
    text_at(11,11,hz==20?"20 FPS":hz==25?"25 FPS":"30 FPS");
    text_at(11,13,goal==15?"15   ":goal==10?"10   ":goal==5?"5    ":"LIBRE");
    text_at(11,15,audio==0?"TODO ":audio==1?"EFX  ":audio==2?"BGM  ":"OFF  ");
}
void options_screen(void){
    probe=0x70;
    link_stop();music(0);screen=MENU;idle=0;paused=0;
    menu_screen();
    update_options();
    DISPLAY_ON;
    probe=0x71;
}
void start_match(uint8_t mask){
    probe=0x70;
    match_seed=(0x59d5u+idle*173u+(uint16_t)match_id++*1307u)|1u;
    if(!mask) match_seed=0x7135;
    new_match(mask,match_seed);
    ended=score1=score2=server=finish=pending=slow=break_ticks=0;
    hud_dirty=0;wait_ticks=71; phase=0;
    rate=hz==20?87780UL:hz==25?109725UL:131670UL;
    field_screen(goal);
    draw();
    if(!mask){link_begin(play_mode-1);light(16);footer(8);}
    screen=MATCH;
    music(audio==0||audio==2);
    DISPLAY_ON;
    probe=0x72;
}
static void menu(void){
    ++idle;
    if(edge&(J_START|J_A)) {fade_select(play_mode==0?2:play_mode==1?1:play_mode==4?3:0);return;}
    if(edge&(J_UP|J_DOWN|J_SELECT|J_RIGHT|J_LEFT|J_B)){
        idle=0;
        if(edge&J_UP) cursor=(cursor+3)&3;
        else if(edge&(J_DOWN|J_SELECT)) cursor=(cursor+1)&3;
        else {
            uint8_t next=!(edge&J_LEFT);
            switch(cursor){
                case 0:
                    play_mode=next ? (play_mode==4?0:play_mode+1) : (play_mode==0?4:play_mode-1);break;
                case 1:
                    hz=next ? (hz==30?20:hz+5) : (hz==20?30:hz-5);break;
                case 2:
                    goal=next ? (goal==15?0:goal+5) : (goal==0?15:goal-5);break;
                default:audio=(audio+(next?1:3))&3; break;
            }
        }
        update_options();
        if(audio<2) sample(S_PI);
    }
    if(idle>=(hz==20?672:hz==25?538:448))fade_select(3);
}
static void decode(Input *u,uint8_t v){
    u->x=v&J_LEFT ? -1 : v&J_RIGHT ? 1:0;
    u->y=v&(J_UP|J_A) ? -1 : v&J_DOWN ? 1:0;
    u->hit=!!(v&J_B);
}
static void play(void) {
    if(wait_ticks) {
        wind_step();
        --wait_ticks;
        if(!score1&&!score2){
            if(wait_ticks>=55)light(71-wait_ticks);
            if(wait_ticks==54)banner(1);
            if(wait_ticks==47)banner(2);
            if(wait_ticks==38)banner(3);
            if(wait_ticks==28)banner(4);
            if(wait_ticks==18)banner(5);
            if(wait_ticks==8)banner(6);
            if(!wait_ticks)banner(0);
        }else{
            // Never put a full palette pass and a banner upload on the same scan.
            if(wait_ticks>=14&&(wait_ticks%5))light(30-wait_ticks);
            if(!(wait_ticks%5))banner((wait_ticks/5)&1?7:0);
        }
        return;
    }
    if(break_ticks){
        light((break_ticks-1)*3);
        if(--break_ticks==0){
            serve(server);
            probe=0x55;
            wait_ticks=30;footer(cpu_mask==3?6:0);
            draw();
        }
        return;
    }
    if(slow) {
        uint8_t interval=hz==20?4:hz==25?5:6;
        if(--slow%interval) return;
        if(!slow) break_ticks=6;
    }
    wind_step();
    if(!link_role){pad=(held&~J_B)|pending;pending=0;pad2=pad;}
    decode(&in1,cpu_mask&1?0:pad);decode(&in2,cpu_mask&2?0:pad2);
    probe=0x31;
    step();
    probe=0x32;
    if(audio<2){if(voice_sound)sample(voice_sound);if(sound)sample(sound);}
    draw();
    if(ball.radius)ball.radius-=2;
    if(ended) {
        if(++finish>=211 || (finish>=70&&(pad&J_B)))title_screen();
        return;
    }
    if(goal && on_floor && !slow && !break_ticks){
        server=ball.fx<216;
        if(server)++score2;else ++score1;
        hud_dirty=1;
        if(score1==goal||score2==goal) {
            ended=left.ended=right.ended=1;
            left.won=!server;right.won=server;
            probe=0x56;

        } else {
            slow=hz==20?24:hz==25?30:36;

        }
    }
}
static void redraw_hud(void) {
    if(hud_dirty==1){
        points(server,server?score2:score1);
        footer((ended?4:2)+server);
        hud_dirty=ended?2:0;
    }else {banner(8);hud_dirty=0;}
}
static void free_frame(void){
    if(hud_dirty){redraw_hud();return;}
    if(paused)return;
    if(ended){
        if(finish==15)banner(9);
        if(finish==30)banner(10);
        if(finish==50)banner(11);
    }
    else if(!slow&&!break_ticks)beach_step();
}
static void link_frame(void){
    uint8_t due=0,status;
    if(edge&J_SELECT){title_screen();return;}
    pending|=edge&(J_A|J_B|J_UP|J_START);
    phase+=rate;
    if(phase>=262144UL){phase-=262144UL;due=1;}
    status=exchange(due);
    if(status==0) {if(link_status==3)free_frame();return;}
    if(status==2){
        phase=0;rate=hz==20?87780UL:hz==25?109725UL:131670UL;
        if(goal){points(0,0);points(1,0);}
        else no_points();
        footer(goal?0:7);return;
    }
    if(status==3){footer(9);audio_hold=1;return;}
    if((pad|pad2)&J_START){
        if(ended){title_screen();return;}
        paused=!paused;audio_hold=paused;
        footer(paused?1:(goal?0:7));return;
    }
    if(!paused)play();
}
static void game_frame(void){
    if(link_role){link_frame();return;}
    if((edge&J_SELECT)&&(paused||ended||cpu_mask==3)){title_screen();return;}
    if(edge&J_START){
        if(ended||cpu_mask==3){title_screen();return;}
        paused=!paused;audio_hold=paused;
        pending=0;
        footer(paused?1:(goal?0:7));
        return;
    }
    if(paused)return;
    if(cpu_mask==3 && (edge&(J_B|J_A))){title_screen();return;}
    if(!wait_ticks&&!break_ticks)pending|=edge&(J_A|J_B|J_UP);
    phase+=rate;
    if(phase>=262144UL){phase-=262144UL;play();}
    else free_frame();
}
/* Checking VBlank with interrupts disabled prevents a lost wake-up if
 * a timer interrupt happens to return just before the VBlank interrupt. */
static void frame_sync(void) __naked {
    __asm
        xor a
        ldh (__vbl_done),a
00901$:
        di
        ldh a,(__vbl_done)
        or a
        jr nz,00902$
        ei
        halt
        nop
        jr 00901$
00902$:
        ei
        ret
    __endasm;
}
void main(void) {
    SWITCH_ROM(1);
    BGP_REG=0xe4;OBP0_REG=0xe0;OBP1_REG=0xe0;
    SPRITES_8x8;SHOW_BKG;HIDE_WIN;
    goal=15;hz=25;play_mode=cursor=audio=last=match_id=0;
    init_audio();
    boot_screen();
    for(;;){
        frame_sync();
        probe=0x11;
        held=joypad();edge=held&~last;last=held;
        if(screen==MENU)menu();
        else if(screen==MATCH)game_frame();
        else{
            front_frame();
            if(transition){
                if(transition==1)options_screen();
                else start_match(transition-2);
                transition=0;
            }
        }
        probe=0x22;
    }
}
