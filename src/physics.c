/* Adapted from the supplied Kyutae Lee / gorisanson JavaScript physics.
 * The two prediction rules deliberately differ from the actual pillar. */
#include "physics.h"
#ifdef __SDCC
#include <gb/gb.h>
#endif

Player left, right;
Ball ball;
Input in1,in2;
uint16_t rng;
uint8_t sound, voice_sound, cpu_mask, on_floor;
static uint8_t valid_land;
static const uint8_t third[] = {
    0,0,0,1,1,1,2,2,2,3,3,3,4,4,4,5,5,5,6,6,6,7,7,7,8,8,8,9,9,9,10,10,10
};
static uint16_t random15(void) {
    uint16_t a = rng;
    a ^= (uint16_t)(a << 7);
    a ^= a >> 9;
    rng = a ^ (uint16_t)(a << 8);
    return rng >> 1;
}
static inline int16_t mag(int16_t v) { return v < 0 ? -v : v; }
static inline int8_t speed(int8_t v) { return v < 0 ? -v : v; }

void serve(uint8_t to_right) {
    left.x=36; right.x=396;
    left.y=right.y=244;
    left.vy=right.vy=left.touch=right.touch=0;
    left.frame=right.frame=left.state=right.state=0;
    left.swing=right.swing=1;
    left.delay=right.delay=0;
    left.bold=(uint8_t)(random15()%5u);
    right.bold=(uint8_t)(random15()%5u);
    ball.x=to_right ? 376 : 56;
    ball.y=0; ball.vy=1; ball.vx=0;
    ball.radius=ball.power=valid_land=on_floor=sound=0;
}

void new_match(uint8_t mask, uint16_t seed) {
    cpu_mask=mask; rng=seed ? seed : 1;
    left.dive=right.dive=0; left.rest=right.rest=-1;
    left.ended=right.ended=left.won=right.won=left.stand=right.stand=0;
    ball.prev=ball.older=ball.fx=ball.fy=ball.land=0;
    ball.py=ball.oy=ball.spin=ball.rot=0;
    serve(0);
}

#ifdef SIM_TABLES
extern uint8_t flight_rom[65536];
#define SWITCH_ROM(b) ((void)0)
#endif
/* Shared with the register-based predictor on SM83. */
int16_t px, pv;
int8_t dx;
uint8_t py, power_path;
static uint16_t budget;

/* Power search has just four horizontal velocities. Jump directly to
 * the first possible descending contact, then test at most 12 positions
 * before landing. In the lookup domain every reflected path has a finite
 * solution, verified by tools/flight.mjs. A sentinel requests the scalar path. */
#ifdef __SDCC
int16_t fast_shot(int8_t vx, int16_t vy);
int16_t regular(void);
#elif defined(SIM_TABLES)
#ifdef SIM_TABLES
extern uint8_t shot_rom[524288];
#endif
static int16_t fast_shot(int8_t vx, int16_t vy){
    uint8_t y=ball.y, n=0, bank, k, v;
    uint16_t x=ball.x, pos;
    const uint8_t *page;
    const uint16_t *path;
    if(vy < -80 || vy>78 || (vy&1)) return -1;
    k=(uint8_t)((vy+80)>>1);bank=4;
    while(k>=20){++bank;k-=20;}
#ifdef SIM_TABLES
    page=flight_rom+(bank-4)*16384+(((uint16_t)k<<8)+y)*3u;
#else
    SWITCH_ROM(bank);
    page=(const uint8_t *)(0x4000u+(((uint16_t)k<<8)+y)*3u);
#endif
    n=page[0];y=page[1];v=page[2];
    k=speed(vx)==10?0:8;
    bank=56+(k>>1)+(x>>7);
#ifdef SIM_TABLES
    path=(const uint16_t*)(shot_rom+((uint32_t)(bank-32)<<14)+((x&127u)<<7));
#else
    SWITCH_ROM(bank);
    path=(const uint16_t*)(0x4000u+((x&127u)<<7));
#endif
    path+=n;
    if(y==255) return path[-1]&511;
    for(;;){
        pos=*path++;
        x=pos&511;
        if(x>=192 && x<=240) {
            if(v>24) return -1;
            bank=31+v;
            uint16_t off=((uint16_t)k<<10) | ((pos&512)<<3) | ((x-192)*80u+y-177);
#ifdef SIM_TABLES
            page=shot_rom+((uint32_t)(bank-32)<<14)+off;
#else
            SWITCH_ROM(bank);
            page=(const uint8_t *)(0x4000u+off);
#endif
            return (int16_t)x+(int8_t)*page*10;
        }
        if((uint16_t)y+v>252) return x;
        y+=v++;
    }
}
#endif


int16_t predict(int8_t vx,int16_t vy,uint8_t smash) {
    int16_t t;
#ifdef SIM_TABLES
    if(smash) {
        t=fast_shot(vx,vy);
        SWITCH_ROM(1);
        if(t>=0)return t;
    }
#endif
    px=ball.x;py=ball.y;pv=vy;dx=vx;
#ifdef __SDCC
    power_path=smash;
    if(vy>=-127 && vy<=127)return regular();
#endif
    budget=1000;
    for(;;) {
        t=px+dx;
        if(t<20 || t>432) dx=-dx;
        if(py+pv<0) pv=1;
        if(px>=192 && px<=240 && py>176) {
            if(smash || py<192) {
                if(pv>0) pv=-pv;
            } else dx=px<216 ? -speed(dx) : speed(dx);
        }
        t=py+pv;
        if(t>252 || !--budget) return px;
        py=(uint8_t)t;
        px+=dx; ++pv;
    }
}

static void world(void) {
    int16_t t;
    int8_t spin;
    on_floor=0;
    ball.older=ball.prev; ball.oy=ball.py;
    ball.prev=ball.x; ball.py=ball.y;
    spin=ball.spin+ball.vx/2;
    if(spin<0) spin+=50;
    else if(spin>50) spin-=50;
    ball.spin=(uint8_t)spin;
    ball.rot=(uint8_t)spin/10u;
    t=ball.x+ball.vx;
    if(t<20 || t>432) ball.vx=-ball.vx;
    if(ball.y+ball.vy<0) ball.vy=1;
    if(ball.x>=192 && ball.x<=240 && ball.y>176) {
        if(ball.y==192) valid_land=0;
        if(ball.y<=192) {
            if(ball.vy>0) ball.vy=-ball.vy;
        } else ball.vx=ball.x<216 ? -speed(ball.vx) : speed(ball.vx);
    }
    t=ball.y+ball.vy;
    if(t>252) {
        sound=S_FLOOR; on_floor=1; valid_land=0;
        ball.vy=-ball.vy; ball.y=252;
        ball.fx=ball.x; ball.fy=272; ball.radius=20;
        return;
    }
    ball.y=(uint8_t)t; ball.x+=ball.vx; ++ball.vy;
}

#ifdef __SDCC
int16_t trial_v, rival_x;
int8_t trial_y,trial_x,trial_dir;
uint8_t trial_side;
uint8_t six(void);
int16_t fallback_shot(void) {
    int8_t v=trial_x?20:10;
    return predict(ball.x>=216?-v:v,trial_y? (trial_y<0?-trial_v:trial_v):0,1);
}
static uint8_t best_hit(Player *p, const Player *op, Input *u,uint8_t side) {
    trial_v=mag(ball.vy)*2;
    rival_x=op->x;
    trial_dir=(random15()&1) ? 1 : -1;
    trial_side=side;
    if(!six())return 0;
    u->hit=1; u->x=trial_x;
    u->y=mag(op->x-p->x)<80?-1:trial_y;
    return 1;
}
#else
static uint8_t best_hit(Player *p, const Player *op, Input *u,uint8_t side) {
    /* Hoist the several full-width operands shared by all six trials. */
    static uint16_t rival,target;
    static int16_t vertical,trial;
    static int8_t dir,v,y;
    static uint8_t j,wide;
    rival=(uint16_t)op->x;
    vertical=mag(ball.vy)*2;
    dir=(random15()&1) ? -1 : 1;
    wide=1;
    do{
        v=wide?20:10;
        if(ball.x>=216)v=-v;
        y=-dir;
        for(j=0;j!=3;j++) {
            trial=!y?0:(y<0?-vertical:vertical);
            target=predict(v,trial,1);
            /* All landings are in [20,432]. Hence the JS bounds for
             * 0/216 and 216/648 reduce to these two comparisons. */
            if((side?target<=216:target>=216) && (uint16_t)(target+64u-rival)>128u) {
                u->x=wide;
                u->y=mag(op->x-p->x)<80 ? -1 : y;
                u->hit=1;return 1;
            }
            y+=dir;
        }
    }while(wide--);
    return 0;
}

#endif

#define side 0
#define p (&left)
#define u (&in1)
#define op (&right)
#define DECIDE decide_left
#define MOVE move_left
#define CONTACT contact_left
#include "player.inc"

#define side 1
#define p (&right)
#define u (&in2)
#define op (&left)
#define DECIDE decide_right
#define MOVE move_right
#define CONTACT contact_right
#include "player.inc"

void step(void) {
    voice_sound=sound=0;
    world();
    /* Both decisions see the same ball. The second sees the moved P1.
     * Between contacts a suffix of the same prediction has the same end,
     * except at the intentional 192 boundary handled by world(). */
    if(!valid_land) { ball.land=predict(ball.vx,ball.vy,0);valid_land=1; }
    if(cpu_mask & 1) decide_left();
    move_left();
    if(cpu_mask & 2) decide_right();
    move_right();
    contact_left();
    contact_right();
}
