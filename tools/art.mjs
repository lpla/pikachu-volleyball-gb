/* Offline atlas-to-Game-Boy compiler. All artwork comes from the reference project's
 * local sprite_sheet and the small HUD primitives below. No network. */
import {readFileSync as read, writeFileSync as write} from 'node:fs';
import {execFileSync} from 'node:child_process';
const base=process.argv[2]+'/src/resources/assets/images/sprite_sheet';
const {frames,meta}=JSON.parse(read(base+'.json'));
const buf=execFileSync('ffmpeg',['-v','error','-i',base+'.png','-f','rawvideo','-pix_fmt','rgba','-'],{maxBuffer:4<<20});
const W=meta.size.w;
const board=(w,h,color=0)=>Array.from({length:h},()=>Array(w).fill(color));
const put=(a,x,y,v)=>{if(y>=0&&y<a.length&&x>=0&&x<a[0].length)a[y][x]=v};
const rect=(a,x,y,w,h,c)=>{for(let j=y;j<y+h;j++)for(let i=x;i<x+w;i++)put(a,i,j,c)};
function copy(dst,src,x,y,transparent=-1) {
    src.forEach((r,j)=>r.forEach((c,i)=>{if(c!==transparent)put(dst,x+i,y+j,c)}));
}
function reduce(id,w,h,kind){
    const src=frames[id+'.png'].frame;
    const out=board(w,h);
    for(let j=0;j<h;j++)for(let i=0;i<w;i++){
        let yellow=0,cyan=0,cr=0,cg=0,cb=0;let count=[0,0,0,0], red=0,black=0,white=0,green=0,blue=0,sum=0;
        const x0=i*src.w/w,x1=(i+1)*src.w/w,y0=j*src.h/h,y1=(j+1)*src.h/h;
        for(let y=Math.floor(y0);y<Math.ceil(y1);y++)for(let x=Math.floor(x0);x<Math.ceil(x1);x++){
            const t=((y+src.y)*W+src.x+x)*4,r=buf[t],g=buf[t+1],b=buf[t+2];
            const wt=(Math.min(x+1,x1)-Math.max(x,x0))*(Math.min(y+1,y1)-Math.max(y,y0))/((x1-x0)*(y1-y0));
            if(buf[t+3]<128||(kind==='sit'&&g>r+40))continue;
            count[0]+=wt;
            if(kind==='rgb'){cr+=r*wt;cg+=g*wt;cb+=b*wt;}
            if(r>160&&g>130&&b<90)yellow+=wt;
            if(g>160&&b>165&&r<140)cyan+=wt;
            if(r>120&&g<85&&b<85)red+=wt;
            if(r<65&&g<65&&b<65)black+=wt;
            if(r>195&&g>195&&b>195)white+=wt;
            if(g>r*1.35 && g>b*1.1)green+=wt;
            if(b>r+45)blue+=wt;
            sum+=(r+g+b)*wt/3;
        }
        let c=0;
        switch(kind){
        case 'pika': case 'sit':
            if(count[0]>.24)c=(black>.20||count[0]<.61)?3:red>.23?2:1;
            if(red>.42)c=2;
            break;
        case 'ball':
            if(count[0]>.30)c=(black>.22||count[0]<.70)?3:red>.33?2:1;
            if(white>.12)c=1;
            break;
        case 'emblem': c=yellow>.23?0:red>.31?1:4;break;
        case 'logotype': c=yellow>.21?0:black>.19?1:4;break;
        case 'sit-bg': c=black>.25||red>.16?3:yellow>.50?1:2;break;
        case 'subtitle': c=cyan>.17?0:3;break;
        case 'rgb': c=[cr,cg,cb];break;
        case 'numeric': c=red>.24?2:black>.3?3:1;break;
        case 'start': c=(yellow+red)>.40?2:1;break;
        case 'foam': c=count[0]<.35?4:blue>.24?3:sum<130?2:sum<190?1:0;break;
        case 'logo': c=count[0]>.3?black>.27?2:1:0;break;
        case 'mountain': c=green>.28?3:blue>.55?1:sum>167?0:sum>114?1:2;break;
        case 'cloud': c=count[0]<.33?1:black>.18||sum<94?3:sum<154||((i*3+j)%7===0&&sum<182)?2:0;break;
        case 'red': c=red>.24?3:sum<125?2:sum>175?0:1;break;
        case 'trail': c=count[0]>.19 ? black>.20 ? 3 : 2 : 0;break;
        case 'flash': c=count[0]>.36 ? 1:0;break;
        default:c=count[0]-black>.29?1:0;
        }
        out[j][i]=c;
    }
    // A sub-pixel contour should never disappear against a white DMG cloud.
    if(kind==='pika'||kind==='sit'||kind==='ball'){
        const mask=out.map(r=>r.slice());
        for(let y=0;y<h;y++)for(let x=0;x<w;x++){
            if(!out[y][x]&&[[0,-1],[0,1],[1,0],[-1,0]].some(([u,v])=>[1,2].includes(mask[y+v]?.[x+u])))out[y][x]=3;
        }
    }
    return out;
}
const font={
' ': [0,0,0,0,0,0,0],A:[14,17,17,31,17,17,17],B:[30,17,17,30,17,17,30],C:[15,16,16,16,16,16,15],
D:[30,17,17,17,17,17,30],E:[31,16,16,30,16,16,31],F:[31,16,16,30,16,16,16],G:[14,17,16,23,17,17,15],
H:[17,17,17,31,17,17,17],I:[14,4,4,4,4,4,14],J:[7,2,2,2,18,18,12],K:[17,18,20,24,20,18,17],
L:[16,16,16,16,16,16,31],M:[17,27,21,21,17,17,17],N:[17,25,25,21,19,19,17],O:[14,17,17,17,17,17,14],
P:[30,17,17,30,16,16,16],Q:[14,17,17,17,21,18,13],R:[30,17,17,30,20,18,17],S:[15,16,16,14,1,1,30],
T:[31,4,4,4,4,4,4],U:[17,17,17,17,17,17,14],V:[17,17,17,17,17,10,4],W:[17,17,17,21,21,21,10],
X:[17,17,10,4,10,17,17],Y:[17,17,10,4,4,4,4],Z:[31,1,2,4,8,16,31],
'0':[14,17,19,21,25,17,14],'1':[4,12,4,4,4,4,14],'2':[14,17,1,2,4,8,31],'3':[30,1,1,14,1,1,30],
'4':[2,6,10,18,31,2,2],'5':[31,16,16,30,1,1,30],'6':[14,16,16,30,17,17,14],'7':[31,1,2,4,8,8,8],
'8':[14,17,17,14,17,17,14],'9':[14,17,17,15,1,1,14],'<':[0,2,4,8,4,2,0],'>':[0,8,12,14,12,8,0],
'-':[0,0,0,31,0,0,0],'+':[0,4,4,31,4,4,0],'.':[0,0,0,0,0,6,6],'!':[4,4,4,4,4,0,4],'/':[1,1,2,4,8,16,16]};
function label(a,x,y,text,c=0){
    for(const ch of text) {
        font[ch].forEach((bits,j)=>{for(let i=0;i<5;i++)if(bits&(16>>i))put(a,x+i,y+j,c)});
        x+=8;
    }
}
function tile(a,x,y) {
    let v=[];
    for(let j=0;j<8;j++){
        let hi=0,lo=0;
        for(let i=0;i<8;i++){const c=a[y+j]?.[x+i]||0;hi=hi*2+(c>>1);lo=lo*2+(c&1)}
        v.push(lo,hi);
    }
    return v;
}
const bank=()=>({tiles:[],lookup:new Map()});
function pattern(set,bytes){
    const key=bytes.join(',');
    if(!set.lookup.has(key)){ set.lookup.set(key,set.tiles.length);set.tiles.push(bytes) }
    return set.lookup.get(key);
}
function index(a,set){
    let ids=[];
    for(let y=0;y<a.length;y+=8)for(let x=0;x<a[0].length;x+=8)ids.push(pattern(set,tile(a,x,y)));
    return ids;
}
let src='/* generated */\n',hdr='#pragma once\n#include <stdint.h>\n';
function data(name,values,type='uint8_t'){
    values=values.flat(Infinity);
    if(type==='uint8_t'&&values.some(x=>x===undefined||x<0||x>255))throw Error(name);
    hdr+='extern const '+type+' '+name+'['+values.length+'];\n';
    src+='const '+type+' '+name+'['+values.length+']={\n';
    for(let j=0;j<values.length;j+=32)src+='  '+values.slice(j,j+32).join(',')+',\n';
    src+='};\n';
}
function define(k,v){hdr+='#define '+k+' '+v+'\n'}
const obj=bank(), poses=[],balls=[];
for(let s=0;s<7;s++)for(let f=0;f<([5,5,5,2,1,5,5][s]);f++){
    const a=reduce('pikachu/pikachu_'+s+'_'+f,24,24,'pika');
    // Retain a one-pixel highlight between the eye and the outline.
    // The automatic area filter merges the two in several side poses.
    if(s<=2){
        const y=s===0?6:8;
        if(s===0||s===1||f===0||f===4){
            for(let j=y-1;j<=y+1;j++){
                let edge=a[j].lastIndexOf(3);
                if(edge>=20) {
                    for(let x=17;x<edge;x++)a[j][x]=1;
                    if(j>=y)a[j][18]=3;
                }
            }
        }
        let cheek=s===0?9:10;
        for(let j=0;j<2;j++)for(let i=0;i<2;i++)a[j+cheek][18+i]=2;
    }
    poses.push(index(a,obj));
}
data('poses',[...poses,...poses.map(p=>[p[2],p[1],p[0],p[5],p[4],p[3],p[8],p[7],p[6]])]);
for(const s of ['0','1','2','3','4','hyper','trail','punch']){
    const a=reduce('ball/ball_'+s,16,16,s==='trail'?'trail':s==='punch'?'flash':'ball');
    if(s==='hyper'||s==='trail')for(let j=0;j<16;j++)for(let i=0;i<16;i++)if((i+j)%2)a[j][i]=0;
    if(s==='hyper'){
        const source=reduce('ball/ball_0',16,16,'ball');
        for(let y=0;y<16;y++)for(let x=0;x<16;x++)a[y][x]=(x+y)%2?0:source[y][x];
    }
    balls.push(index(a,obj));
}
data('balls',balls);
const glint=[];
for(const w of [8,5,3]){
    const a=board(8,8);
    copy(a,reduce('ball/ball_punch',w,w,'flash'),(8-w)>>1,(8-w)>>1);
    glint.push(index(a,obj));
}
data('glint',glint);
const shadow=board(16,8);
for(let x=1;x<15;x++)for(let y=0;y<3;y++)if((x+y)%2 && (x-7.5)**2+15*(y-1)**2<45)shadow[y][x]=3;
data('shade',index(shadow,obj));
define('OBJ_COUNT',obj.tiles.length);data('obj_tiles',obj.tiles);
const scene=board(160,144,1),attr=board(20,18,0);
for(const [x,y,w] of [[8,22,19],[56,22,21],[112,22,19],[136,22,19],[0,42,19],[136,46,19],[32,62,21],[96,62,19],[120,62,19],[144,61,19]]){
    copy(scene,reduce('objects/cloud',w,Math.round(w*.46),'cloud'),x,y);
}
copy(scene,reduce('objects/mountain',160,23,'mountain'),0,85);
rect(attr,0,10,20,2,1);rect(attr,0,12,20,1,2);
for(let j=104;j<108;j++)for(let i=0;i<160;i++)scene[j][i]=(j===107||((2*j+i)&7)===1)?3:1;
const soil=reduce('objects/ground_red',8,6,'red');
for(let i=0;i<20;i++)copy(scene,soil,i*8,108);
rect(attr,0,13,20,1,3);
rect(scene,0,114,160,14,1);
rect(scene,0,114,160,1,0);
for(let x=0;x<160;x++)for(let y=116;y<128;y++){
    if((x+3*y)%8===0)scene[y][x]=2;
    if((3*x+y)%8===0)scene[y][x]=0;
}
rect(scene,5,115,150,1,3);rect(scene,0,120,160,1,3);
for(let j=0;j<5;j++)scene[115+j][5-j]=scene[115+j][154+j]=3;
rect(attr,0,14,20,4,4);
for(let y=83;y<120;y++){
    rect(scene,78,y,4,1,3);rect(scene,79,y,2,1,2);scene[y][79]=0;
}
rect(scene,77,82,6,4,3);rect(scene,78,81,4,6,3);rect(scene,78,83,4,2,0);rect(scene,79,82,2,4,0);
scene[83][80]=scene[84][80]=2;
rect(attr,9,10,2,4,5);rect(attr,9,14,2,1,4);rect(attr,9,12,2,1,2);rect(attr,9,13,2,1,3);
// Extend sky and beach over the spare LCD lines. The collision origin stays at 16.
rect(attr,0,0,20,2,6);rect(attr,0,15,20,3,7);
rect(attr,6,5,8,2,6);
rect(scene,0,128,160,16,1);
// Use the same sea tile for each 16-pixel strip at the front of the court.
const surf=[],foam=reduce('objects/wave',16,16,'foam');
for(let h=0;h<=8;h++){
    let a=board(16,24,1);
    for(let y=0;y<24;y++)for(let x=0;x<16;x++){
        if((x+3*y)%8===0)a[y][x]=0;
        if((3*x+y)%8===0)a[y][x]=0;
        const top=14-Math.round(1.47*h)+Math.round(Math.cos(Math.PI*x/8));
        if(y>=top)a[y][x]=y===top?0:y<top+2?2:(x+y*3)%8===0?2:3;
        const q=foam[y-top]?.[x];
        if(q!==undefined&&q!==4&&y-top<6)a[y][x]=q===0?0:q===3?3:2;
    }
    for(let x=0;x<16;x++)a[0][x]=3;
    surf.push([tile(a,0,0),tile(a,8,0),tile(a,0,8),tile(a,8,8),tile(a,0,16),tile(a,8,16)]);
}
data('surf',surf);
const title=board(160,144,3),tattr=board(20,18,6);
rect(tattr,0,0,13,5,0);
rect(tattr,0,5,13,2,1);
rect(tattr,13,0,7,7,2);
const logo=reduce('messages/ja/pikachu_volleyball',99,32,'logo').map(r=>r.map(x=>[3,0,2][x]));
copy(title,logo,3,7,3);
copy(title,reduce('messages/ja/pokemon',88,14,'letter').map(r=>r.map(x=>x?0:3)),8,40,3);
copy(title,reduce('sitting_pikachu',53,53,'sit').map(r=>r.map(x=>[3,0,2,3][x])),104,1,3);
for(let [x,y] of [[8,7],[64,9],[90,4],[14,37],[141,6],[151,54]]){
    rect(title,x-2,y,5,1,1);rect(title,x,y-2,1,5,1);put(title,x,y,0);
}
label(title,9,57,'PIKACHU VOLLEYBALL');
rect(title,8,67,144,1,2);
rect(tattr,0,7,20,2,3);
rect(tattr,0,9,2,7,4);rect(tattr,10,9,10,7,5);
rect(title,0,128,160,16,2);rect(tattr,0,16,20,2,3);
label(title,21,133,'START  >  JUGAR',0);
const b=bank(),m=bank();
const letters=' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789>-';
const fontMap=Array(91).fill(0),hudMap=fontMap.slice();
for(const ch of letters){
    const a=board(8,8,3);label(a,1,0,ch);
    fontMap[ch.charCodeAt(0)]=index(a,m)[0];
    if(' PAUSLECT-MNOGJ12RDIK'.includes(ch))hudMap[ch.charCodeAt(0)]=index(a,b)[0];
}
data('hud',hudMap);
function reserve(n){const k=b.tiles.length;for(let i=0;i<n;i++)b.tiles.push(Array(16).fill(0));return k}
define('BANNER',reserve(16));
const ocean=reserve(6);
define('OCEAN',ocean);
b.tiles.splice(ocean,6,...surf[0]);
const puff=reserve(6);
define('PUFF',puff);
const puffs=[];
for(let w of [18,20,22]){
    const a=board(24,16,1),h=Math.round(w*.49);
    copy(a,reduce('objects/cloud',w,h,'cloud'),(24-w)>>1,10-(h>>1));
    puffs.push(Array.from({length:6},(_,i)=>tile(a,i%3*8,i<3?0:8)));
}
b.tiles.splice(puff,6,...puffs[0]);
data('clouds',puffs);
const counter=reserve(12);
define('COUNTER',counter);
const digits=[];
for(let i=0;i<10;i++){
    let q=reduce('number/number_'+i,15,15,'numeric'),a=board(16,16,1);
    for(let y=0;y<15;y++)for(let x=0;x<15;x++){
        if(q[y][x]===2) a[y+1][x+1]=3;
    }
    copy(a,q,0,0,1);
    digits.push([tile(a,0,0),tile(a,8,0),tile(a,0,8),tile(a,8,8)]);
}
b.tiles.splice(counter,12,...digits[1],...digits[0],...digits[0]);
data('digits',digits);
const map=index(scene,b),menu=index(title,m);
for(let [x,y] of [[1,2],[14,2],[12,7]]){
    for(let i=0;i<6;i++)map[x+i%3+(y+(i>=3))*20]=puff+i;
}
for(let i=0;i<60;i++)map[300+i]=ocean+(i&1)+2*Math.floor(i/20);
const strip=board(96,16,1);
copy(strip,reduce('objects/cloud',19,9,'cloud'),16,6);
copy(strip,reduce('objects/cloud',21,10,'cloud'),64,6);
const ext=index(strip,b);
console.log('map',b.tiles.length);
const banners=[];
for(const [id,w] of [['ja/game_start',18],['ja/game_start',28],['ja/game_start',39],['ja/game_start',49],['ja/game_start',57],['ja/game_start',62],['common/ready',38],['common/game_end',60],['common/game_end',51],['common/game_end',44],['common/game_end',38]]){
    const bg=board(64,16,1),h=Math.min(15,Math.round(w/(id.includes('ready')?3.3:4)));
    const fg=reduce('messages/'+id,w,h,'start');
    const x0=(64-w)>>1,y0=(16-h)>>1;
    for(let j=0;j<h;j++)for(let i=0;i<w;i++)if(fg[j][i]===2)put(bg,i+x0+1,j+y0+1,3);
    copy(bg,id.endsWith('game_end')?fg.map(r=>r.map(c=>c===2?0:c)):fg,x0,y0,1);
    banners.push(bg);
}
console.log('OBJ',obj.tiles.length,'BG',b.tiles.length,'SUM',obj.tiles.length+b.tiles.length,'TITLE',m.tiles.length);
if(b.tiles.length+obj.tiles.length>384||m.tiles.length>255||b.tiles.length>255||obj.tiles.length>255)throw Error('tile budget');
const remap=x=>x<128?x:x+Math.max(0,obj.tiles.length-128);
data('letters',fontMap);

data('banners',banners.map(a=>Array.from({length:16},(_,i)=>tile(a,8*(i%8),8*(i>=8)))));

data('sky_ext',ext.map(remap));data('scene',map.map(remap));data('scene_attr',attr);
data('bg_tiles',b.tiles);
define('BG_COUNT',b.tiles.length);
define('BG_CONT',remap(128));
data('title',menu);data('title_attr',tattr);
define('TITLE_COUNT',m.tiles.length);data('title_tiles',m.tiles);
const rgb=h=>{
    const v=parseInt(h,16);
    return ((v>>19)&31)|(((v>>11)&31)<<5)|(((v>>3)&31)<<10);
};
const pal=(s)=>s.trim().split(/\s+/).map(rgb);
data('field_pal',pal('eae9e8 609fed a3a7be 32385e   fffcf6 609fed 7490d0 398646  e3fadd 7789d0 5b993d 1e5b29  ffd9ac 51a145 ee676a 942337  fffae4 ffcf60 f3916c 48263b  fffad5 609fed f45b45 291735   ffff42 609fed ff2022 240f29   fffefe ffde76 83dcff 2367ae'),'uint16_t');
data('menu_pal',pal('ffe329 fffde3 f68b27 111738  6cf5ed fffeff 58bfe2 111738  ffe62c ffffff f74745 111738  fffbe1 ffef83 3e59ab 111738   ffd935 6cceef 85bee3 111738  ffdb49 ffeeaa 327cdf 111738  e4f7ff 62cfe7 3676c9 111738'),'uint16_t');
data('sprite_pal',pal('000000 ffea1c f03827 21152c  000000 fff9e4 fe2c2d 15122c  000000 ffe445 376bde 24244c  000000 ffffff 6488cd 75475b  000000 fff987 ff8d42 9b2940'),'uint16_t');
data('scale',Array.from({length:433},(_,i)=>Math.round(i*10/27)));
const fieldValues=src.match(/field_pal\[\d+\]=\{([^}]+)/)[1].trim().split(',').filter(Boolean).map(Number);
const spriteValues=src.match(/sprite_pal\[\d+\]=\{([^}]+)/)[1].trim().split(',').filter(Boolean).map(Number);
const fades=Array.from({length:17},(_,i)=>fieldValues.concat(spriteValues).map(c=>[0,5,10].reduce((v,b)=>v|(Math.round((c>>b&31)*i/16)<<b),0)));
write('build/fades.inc','static const uint16_t court_light[17][52]={\n'+fades.map(a=>'{'+a+'}').join(',\n')+'};\n');
write('build/art.h',hdr);
write('build/art.inc',src);
const {opening}=await import('./opening.mjs');
src='/* Opening frames, UI and palettes. Generated by tools/opening.mjs. */\n';hdr='#pragma once\n#include <stdint.h>\n';
opening({board,put,rect,copy,reduce,tile,index,bank,pattern,define,data,label,pal,write});
write('build/opening.h',hdr);
write('build/opening.inc',src);
