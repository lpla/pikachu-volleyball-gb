/* Compile once per player. Direct WRAM addresses keep pointers and
 * the bound checks for the other half of the court out of the hot path. */
static void DECIDE(void) {
    int16_t target=ball.land;
    int16_t dist=mag(ball.x-p->x);
    int16_t lo=side ? 216 : 0, hi=side ? 432 : 216;
    uint8_t bold=p->bold;
    int8_t vx=speed(ball.vx);
    u->hit=0;u->x=u->y=0;
    /* The JS upper bound here and in the smash choice is 648 for P2. */
    if(dist>100 && vx<bold+5 && !p->stand &&
       (target<=lo || target>=(side ? 648 : 216))) target=lo+108;
    if(mag(target-p->x)>bold+8) u->x=p->x<target ? 1 : -1;
    else if(random15()%20u==0) p->stand=random15()&1;
    if(p->state==IDLE) {
        if(vx<bold+3 && dist<32 && ball.y<10*bold+84 && ball.vy>0) u->y=-1;
        if(ball.land>lo && ball.land<hi && dist>5*bold+64 && ball.x>lo && ball.x<hi && ball.y>174) {
            u->hit=1;u->x=p->x<ball.x ? 1 : -1;
        }
    } else if(p->state==JUMP || p->state==HIT) {
        if(dist>8) u->x=p->x<ball.x ? 1 : -1;
        if(dist<48 && mag((int16_t)ball.y-p->y)<48) {
            best_hit(p,op,u,side);
        }
    }
}

static void MOVE(void) {
    int16_t x=p->x;
    int16_t y;
    if(p->state==DOWN) {
        if(--p->rest < -1) p->state=IDLE;
        return;
    }
    if(p->state<3) x+=u->x*6;
    else if(p->state<5) x+=p->dive*8;
#if side
    p->x=x<248 ? 248 : (x>400 ? 400 : x);
#else
    p->x=x<32 ? 32 : (x>184 ? 184 : x);
#endif
    if(p->state<3 && u->y==-1 && p->y==244) {
        p->vy=-16; p->state=JUMP; p->frame=0;voice_sound=S_JUMP;
    }
    y=p->y+p->vy;
    if(y<244) ++p->vy;
    else if(y>244) {
        y=244; p->vy=0;p->frame=0;
        if(p->state==DIVE) {p->state=DOWN;p->rest=3;}
        else p->state=IDLE;
    }
    p->y=(uint8_t)y;
    if(u->hit) {
        if(p->state==JUMP) {
            p->delay=5;p->frame=0;p->state=HIT;voice_sound=S_HIT;
        } else if(p->state==IDLE && u->x) {
            p->state=DIVE;p->frame=0;p->dive=u->x;p->vy=-5;voice_sound=S_JUMP;
        }
    }
    if(p->state==JUMP) {
        if(++p->frame>=3) p->frame-=3;
    } else if(p->state==HIT) {
        if(p->delay) --p->delay;
        else if(++p->frame>4) {p->frame=0;p->state=JUMP;}
    } else if(p->state==IDLE && ++p->delay>3) {
        p->delay=0;
        if((!p->frame && p->swing<0) || (p->frame>=4 && p->swing>0)) p->swing=-p->swing;
        p->frame+=p->swing;
    }
    if(p->ended) {
        if(!p->state) {
            p->state=p->won?WIN:LOSE;
            if(p->won) voice_sound=S_CHEER;
            p->delay=p->frame=0;
        }
        if(p->frame<4 && ++p->delay>4) {p->delay=0;++p->frame;}
    }
}

static void CONTACT(void) {
    int16_t d=ball.x-p->x;
    if(mag(d)>32 || mag((int16_t)ball.y-p->y)>32) {p->touch=0;return;}
    if(p->touch) return;
    p->touch=1;
    if(d<0) ball.vx=-third[-d];
    else if(d>0) ball.vx=third[d];
    if(!ball.vx) ball.vx=(int8_t)(random15()%3u)-1;
    ball.vy=-mag(ball.vy);
    if(ball.vy > -15) ball.vy=-15;
    if(p->state==HIT) {
        ball.vx=u->x ? 20 : 10;
        if(ball.x>=216) ball.vx=-ball.vx;
        ball.fx=ball.x; ball.fy=ball.y;
        ball.vy=u->y ? (u->y<0 ? ball.vy*2 : -ball.vy*2) : 0;
        ball.radius=20; ball.power=1;sound=S_SMASH;
    } else ball.power=0;
    ball.land=predict(ball.vx,ball.vy,0);
    valid_land=1;
}


#undef p
#undef u
#undef side
#undef op
#undef DECIDE
#undef MOVE
#undef CONTACT
