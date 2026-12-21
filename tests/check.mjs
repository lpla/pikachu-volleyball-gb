/* End-to-end test matrix. The only external input is the joypad and,
 * in paired mode, the eight physical bits of each serial exchange. */
import {readFileSync as read, writeFileSync as write,existsSync} from 'node:fs';
import {execFileSync as exec} from 'node:child_process';
import {createHash} from 'node:crypto';
import {strict as assert} from 'node:assert';
const [ref,same, ...flags]=process.argv.slice(2);
const rom='build/PikaVolley.gb', noi='build/base.noi';
const boot=model=>same+'/build/bin/BootROMs/'+model+'_boot.bin';
const cart=read(rom);
assert.equal(cart.length,2097152);
assert.equal(cart[0x143],128);
assert.equal(cart[0x147],25);
assert.equal(cart[0x148],6);
assert.equal(cart[0x14d],cart.subarray(0x134,0x14d).reduce((a,n)=>(a-n-1)&255,0));
assert.equal(cart.readUInt16BE(0x14e),(cart.reduce((a,n)=>a+n,0)-cart[334]-cart[335])&65535);
const hash=data=>createHash('sha256').update(data).digest('hex');
const result={rom_sha256:hash(cart),clock:4194304,cycles_per_frame:70224,profiles:[],links:[]};
const runner=(cmd,args)=>exec(cmd,args,{encoding:'utf8',timeout:450000,maxBuffer:1600000});
const compare=file=>JSON.parse(runner(process.execPath,['tests/oracle.mjs',ref,file]));
let stats=[];
for(const [profile,mode,count,hz,mask,goal] of [['left',0,4739,25,2,15],['right',2,4599,20,1,0],['demo',1,9399,30,3,5]]){
    let paired;
    for(const model of ['dmg','cgb']){
        const path='build/'+model+'-'+profile;
        const capture=flags.includes('--capture')&&mode===1?1490:0;
        if(!flags.includes('--summarize')){
            const log=runner('build/sameboy',[rom,noi,boot(model),model,mode,count,path,capture]);
            console.log(log.trim());
            write(path+'.log',log);
        }
        const file=path+'.trace';
        const records=read(file);
        if(paired)assert(paired.equals(records),'DMG/CGB trace mismatch, '+profile);
        paired=records;
        const comp=compare(file);
        const [header,...lines]=read(path+'.csv','utf8').trim().split('\n');
        const fields=header.split(',');
        const rows=lines.map(l=>Object.fromEntries(l.split(',').map((x,i)=>[fields[i],Number(x)])));
        const ticks=rows.filter(r=>r.tick);
        const elapsed=rows.map(r=>r.elapsed).sort((a,b)=>a-b);
        const t=ticks.map(r=>r.elapsed).sort((a,b)=>a-b);
        const physics=ticks.map(r=>r.physics).sort((a,b)=>a-b);
        const quant=(a,p)=>a[Math.ceil(p*a.length)-1];
        const max=elapsed.at(-1),misses=elapsed.filter(x=>x>=70224).length;
        assert(rows.length>count*.96 && rows.every(r=>r.audio===0&&r.hz===hz&&r.goal===goal&&r.cpu===mask));
        assert.equal(comp.steps,ticks.length);
        assert.equal(misses,0);
        assert.equal(rows[0].frame,1);
        assert(rows.every((r,i)=>i===0||rows[i-1].frame===r.frame-1),'Skipped VBlank');
        if(goal)assert(rows.some(r=>r.ended===1&&Math.max(r.left,r.right)===goal));
        else assert(rows.every(r=>!r.left&&!r.right&&!r.ended)&&comp.ground>0);
        const paused=rows.filter(r=>r.paused);
        if(mask!==3)assert(paused.length===53&&paused.every(r=>!r.tick));
        const first=ticks[0].frame;
        assert.equal(first,Math.ceil(72*262144/(4389*hz)));
        const last=rows.at(-1);
        const summary={model,profile,hz,goal,frames:rows.length,...comp,first_tick:first,pause:paused.length,
            score:[last.left,last.right],p99_ticks:quant(t,.99),peak_physics:physics.at(-1),peak_total:max,
            peak_percent:+(max*100/70224).toFixed(2),spare:70224-max,misses,trace_sha256:hash(records)};
        const logdata=read(path+'.log','utf8');
        assert(logdata.includes('cgb='+(model==='cgb'?1:0)+' double=0'));
        const obj=logdata.match(/OAM=(\d+) line=(\d+)/),audio=logdata.match(/Events voice=(\d+) impact=(\d+) simultaneous=(\d+)/);
        summary.objects=+obj[1];summary.max_scanline=+obj[2];
        summary.voices=+audio[1];summary.impacts=+audio[2];summary.simultaneous_events=+audio[3];
        assert(summary.voices&&summary.impacts&&summary.objects<=40&&summary.max_scanline<=10);
        const scroll=logdata.match(/Scroll writes=(\d+) late=(\d+) max_lines=(\d+)/);
        summary.scroll_writes=+scroll[1]; summary.late_scroll=+scroll[2]; summary.max_line_delay=+scroll[3];
        assert(summary.scroll_writes>=4*rows.length&&summary.late_scroll===0);
        result.profiles.push(summary);
        stats.push(...elapsed);
        console.log(model,profile,summary.frames,'frames,',comp.steps,'steps, peak',max);
    }
}
result.opening=[];
for(const model of ['dmg','cgb']){
    const path='build/'+model+'-opening';
    if(!flags.includes('--summarize')){
        const log=runner('build/sameboy',[rom,noi,boot(model),model,4,1040,path,flags.includes('--capture')?1000:0]);
        console.log(log.trim());write(path+'.log',log);
    }
    const log=read(path+'.log','utf8');
    const events=log.match(/Opening VBlanks (\d+) (\d+) (\d+) (\d+)/).slice(1).map(Number);
    const tasks=log.match(/Front tasks=(\d+) peak=(\d+) gaps=(\d+)/).slice(1).map(Number);
    assert.deepEqual(events,[396,570,695,768]);
    assert(tasks[0]>740 && tasks[1]<70224 && tasks[2]===0);
    const comp=compare(path+'.trace');
    const images=['studio','slide','main','link'].map(t=>hash(read(path+'-'+t+'.ppm')));
    assert.equal(new Set(images).size,4);
    result.opening.push({model,events,front_frames:tasks[0],peak:tasks[1],gaps:tasks[2],image_hashes:images,...comp});
}
assert(read('build/dmg-opening.trace').equals(read('build/cgb-opening.trace')));
for(const [a,b] of [['dmg','cgb'],['cgb','dmg']]){
    const path='build/'+a+'-'+b;
    if(!flags.includes('--summarize')){
        const log=runner('build/cable',[rom,noi,boot(a),boot(b),a,b,2200,path]);
        console.log(log.trim());write(path+'.log',log);
    }
    const first=path+'1.trace',second=path+'2.trace';
    assert(read(first).equals(read(second)),'Link out of sync');
    const comp=compare(first);
    assert(comp.steps>300);
    result.links.push({j1:a,j2:b,...comp,trace_sha256:hash(read(first))});
}
result.total={frames:stats.length,peak:Math.max(...stats),steps:result.profiles.reduce((s,p)=>s+p.steps,0),link_steps:result.links.reduce((s,p)=>s+p.steps,0)};
if(existsSync('build/host')&&existsSync('build/host-fast'))result.host=JSON.parse(runner(process.execPath,['tests/oracle.mjs',ref]));
console.log(result.total);
write('build/checks.json',JSON.stringify(result,null,2)+'\n');
