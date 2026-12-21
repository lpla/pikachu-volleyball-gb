import {writeFileSync} from "node:fs";
// Each bank holds 20 pages of 256 (delta t, new y, new vy) triples.
// 255 encodes an early floor. Contacts with the pillar are handled later.
const bytes=Buffer.alloc(4*16384,255);
for(let v=-80;v<=78;v+=2) for(let y=0;y<=252;y++){
    let t=0,z=y,w=v;
    while(z<=176 || w<=0){
        if(z+w<0) w=1;
        z+=w++; t++;
        if(z>252){z=255;break;}
    }
    if(t>64||w>255)throw Error('flight table bounds');
    bytes.set([t,z,w],Math.floor((v+80)/40)*16384+((((v+80)/2)%20)*256+y)*3);
}
writeFileSync('build/flight.bin',bytes);

// A power shot always starts toward the other court at speed 10 or 20.
// Cache horizontal trajectories, with sign, and the landing displacement
// after a possible contact with the pillar. The latter is a signed count
// of 10-unit steps, not an approximated coordinate.
const lookup=Buffer.alloc(32*16384,255);
for(let v=1;v<=24;v++)for(const [group,dx] of [10,-10,20,-20].entries()){
    for(let x=192;x<=240;x++)for(let y=177;y<=252;y++){
        let a=x,b=y,c=dx,d=v,t=1000;
        for(;;){
            if(a+c<20||a+c>432)c=-c;
            if(b+d<0)d=1;
            if(a>=192&&a<=240&&b>176&&d>0)d=-d;
            b+=d;
            if(b>252||!--t)break;
            a+=c;d++;
        }
        if(!t)throw Error('cyclic shot needs original budget');
        lookup.writeInt8((a-x)/10,(v-1)*16384+group*4096+(x-192)*80+y-177);
    }
}
for(const s of [10,20])for(let x=20;x<=432;x++){
    let a=x,c=x<216?s:-s;
    for(let n=0;n<64;n++){
        if(a+c<20||a+c>432)c=-c;
        lookup.writeUInt16LE(a+(c<0?512:0),(s===10?24:28)*16384+x*128+2*n);
        a+=c;
    }
}
writeFileSync('build/shots.bin',lookup);
