// Pure acceptance policy: no clock, scheduling, or renderer mutation.
export const SEEK_PREROLL=7200;
export function seekDecision(seconds,frames,ranges,endKnown=false){
 const value=Number(seconds);
 if(!Number.isFinite(value)||!Number.isSafeInteger(frames)||frames<1)return {accepted:false};
 const frame=Math.max(0,Math.min(frames,Math.round(value*48000)));
 if(frame===frames)return {accepted:!!endKnown,frame,end:frame};
 const end=Math.min(frames,frame+SEEK_PREROLL);
 return {accepted:ranges.some(([a,b])=>Number.isSafeInteger(a)&&Number.isSafeInteger(b)&&a<=frame&&b>=end),frame,end};
}
