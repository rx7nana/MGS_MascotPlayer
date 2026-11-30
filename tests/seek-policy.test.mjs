
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {seekDecision} from '../src/seek-policy-v073.js';
globalThis.host={onPreparedPart(){},onPreparation(){},prepared(){throw Error('unexpected scheduling')},vgm(){throw Error('unexpected renderer command')}};
const {AudioTransport:Mgs}=await import('../src/transport-integrated.js');
const {installPriorityTransport}=await import('../src/priority-transport-v021.js');
const {VgmAudioAdapter:Vgm}=await import('../src/vgm-audio-adapter.js');
const results=[];
function test(name,f){return Promise.resolve().then(f).then(()=>results.push({name,pass:true}),e=>{results.push({name,pass:false,error:e.stack});throw e})}
const capture=a=>JSON.stringify({position:a.position,frozen:a.frozen,consumed:a.consumed,mode:a.mode,epoch:a.epoch,seekVersion:a.seekVersion,request:a.request,discontinuity:a.discontinuity,anchor:a.anchor,motion:a.motion,generated:a.generated,queue:a.queue===originalQueue,seekTask:a.seekTask});
let originalQueue;
for(const [label,make]of [['MML',()=>{const a=new Mgs(()=>{});installPriorityTransport(a);return a}],['MGS',()=>{const a=new Mgs(()=>{});installPriorityTransport(a);return a}],['VGM',()=>new Vgm()]]){
 for(const mode of ['playing','paused','generating'])await test(label+' '+mode+' rejects 100 requests without mutation or scheduling',async()=>{const a=make();a.song={frames:480000,seconds:10,metadata:{values:{gain:1}}};a.cacheRanges=[[0,24000],[96000,144000]];a.generated=24000;a.position=a.frozen=.2;a.consumed=9600;a.mode=mode;a.anchor={frame:9600};a.motion={beat:4};originalQueue=a.queue;const before=capture(a);const motion=a.motion;for(let i=0;i<100;i++){const r=await a.seek(5);assert.equal(r.accepted,false)}assert.equal(capture(a),before);assert.equal(a.motion,motion)});
 await test(label+' accepts head and rejects incomplete preroll',()=>{const a=make();a.song={frames:480000};a.cacheRanges=[[0,24000]];a.generated=24000;assert(a.canSeek(0).accepted);assert(a.canSeek(.35).accepted);assert(!a.canSeek(.3501).accepted)});
 await test(label+' finite and EOF policy',()=>{const a=make();a.song={frames:480000};a.generated=480000;a.cacheRanges=[[0,480000]];assert(!a.canSeek(NaN).accepted);assert(!a.canSeek(Infinity).accepted);assert(a.canSeek(9.99).accepted);assert(!a.canSeek(10).accepted);a.finalVerified=true;a.song.finished=true;assert(a.canSeek(10).accepted)});
 if(label!=='VGM')await test(label+' sparse hole and generated island',()=>{const a=make();a.song={frames:480000};a.cacheRanges=[[0,24000],[96000,144000]];a.generated=24000;assert(!a.canSeek(1).accepted);assert(a.canSeek(2).accepted);assert(!a.canSeek(2.9).accepted)});
 else await test('VGM disk generated data remains seekable outside memory window',()=>{const a=make();a.song={frames:480000};a.generated=400000;a.sent=a.consumed=350000;a.waveBlocks.clear();assert(a.canSeek(1).accepted)});
 if(label!=='VGM')await test(label+' cached forward/backward seek while paused',async()=>{const a=make();a.song={frames:480000,seconds:10};a.cacheRanges=[[0,480000]];a.position=a.frozen=1;a.mode='paused';await a.seek(5);assert.equal(a.position,5);assert.equal(a.mode,'paused');await a.seek(.1);assert.equal(a.position,.1);assert.equal(a.mode,'paused')});
}
await test('VGM rechecks generation/track before queue commit',async()=>{const a=new Vgm();a.song={frames:480000,seconds:10};a.generated=48000;a.mode='playing';a.position=a.frozen=.1;host.vgm=async()=>({availableFrames:100,state:'converting'});a.windowAt=()=>{throw Error('must not reset output')};const r=await a.seek(.5);assert.equal(r.accepted,false);assert.equal(a.position,.1);assert.equal(a.mode,'playing')});
await test('short remaining tail needs only remaining valid frames',()=>{assert(seekDecision(.99,48000,[[0,48000]],false).accepted);assert(!seekDecision(.99,48000,[[0,47999]],false).accepted)});
for(const f of ['priority-worker-v021.js','host-bridge.js'])await test('no priority generation route '+f,()=>{const s=fs.readFileSync(new URL('../src/'+f,import.meta.url),'utf8');assert(!s.includes('pendingPriority'));assert(!s.includes('m.priority'));assert(!s.includes("n==='priority'"))});
await test('startup leads unchanged',()=>{const m=fs.readFileSync(new URL('../src/transport-integrated.js',import.meta.url),'utf8');const v=fs.readFileSync(new URL('../src/vgm-audio-adapter.js',import.meta.url),'utf8');assert(m.includes('LEAD=24576, PREROLL=7200'));assert(v.includes('availableFrames>=24576'));assert(v.includes('this.consumed+7200'))});