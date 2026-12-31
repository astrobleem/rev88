import init,{run} from './marty_pixels_wasm32_player.js';
window.sharedState={browserFocus:true,cfg:'static-preview.toml'};
let started=false, mode=null, tandy=null, audio=null;
const start=document.querySelector('#start'), status=document.querySelector('#status'), button=document.querySelector('#run-button'), tb=document.querySelector('#tandy-button'), container=document.querySelector('#marty-canvas-container');
function enableButtons(on){button.disabled=!on;tb.disabled=!on;}
function finish(label){document.querySelector('#mode-label').textContent=label;start.hidden=true;document.body.dataset.machine=mode;document.querySelector('#game-grid').classList.add('active');document.querySelector('#restart-link').hidden=false;}
window.addEventListener('blur',()=>{releaseAllTouch();window.sharedState.browserFocus=false;if(tandy){releaseKeys();tandy.pause();}});
window.addEventListener('focus',()=>{window.sharedState.browserFocus=true;if(tandy)tandy.resume();});
button.addEventListener('click',async()=>{if(started)return;enableButtons(false);status.textContent='Starting the IBM XT…';try{await init();started=true;mode='ibm';run(window.sharedState.cfg);finish('IBM PC/XT · 4.77 MHz · CGA · PC speaker');}catch(error){status.textContent='Could not start: '+error.message;enableButtons(true);started=false;mode=null;console.error(error);}});
function script(url){return new Promise((resolve,reject)=>{let e=document.createElement('script');e.src=url;e.onload=resolve;e.onerror=()=>reject(new Error('Could not load DOSBox'));document.head.append(e);});}
tb.addEventListener('click',async()=>{
 if(started)return;started=true;mode='tandy';enableButtons(false);status.textContent='Starting the Tandy 1000…';
 try{
  const AC=window.AudioContext||window.webkitAudioContext;
  if(AC){audio=new AC({latencyHint:'interactive'});await audio.resume();}
  await script('./dosbox/emulators.js');
  window.emulators.pathPrefix=new URL('./dosbox/',location.href).href;
  const input=await fetch('./bin/REV-TANDY-STATIC-PREVIEW.jsdos');if(!input.ok)throw new Error('Game bundle unavailable');
  tandy=await window.emulators.dosboxWorker(new Uint8Array(await input.arrayBuffer()));
  const frame=document.createElement('canvas');frame.id='tandy-screen';frame.className='tandy-screen';frame.tabIndex=0;frame.setAttribute('aria-label','Tandy 1000 display');container.append(frame);
  let ctx=frame.getContext('2d',{alpha:false}), img=null;
  function resize(w,h){if(w<=0||h<=0)return;frame.width=w;frame.height=h;img=ctx.createImageData(w,h);}
  resize(tandy.width(),tandy.height());
  tandy.events().onFrameSize(resize);
  tandy.events().onFrame((rgb,rgba)=>{
   if(!img)return;
   if(rgba){img.data.set(rgba);}else if(rgb){for(let i=0,j=0;i<rgb.length&&j<img.data.length;i+=3,j+=4){img.data[j]=rgb[i];img.data[j+1]=rgb[i+1];img.data[j+2]=rgb[i+2];img.data[j+3]=255;}}
   ctx.putImageData(img,0,0);
  });
  if(audio){
   let next=audio.currentTime;
   tandy.events().onSoundPush(samples=>{
    if(!samples.length||audio.state!=='running'||!document.hasFocus())return;
    const now=audio.currentTime;
    if(next<now+.01)next=now+.035;
    if(next>now+.25)return;
    const buf=audio.createBuffer(1,samples.length,tandy.soundFrequency());buf.copyToChannel(samples,0);
    const src=audio.createBufferSource();src.buffer=buf;src.connect(audio.destination);src.start(next);next+=buf.duration;
   });
  }
  tandy.events().onExit(()=>{releaseKeys();if(audio)audio.close();document.querySelector('#mode-label').textContent='Tandy 1000 · session ended — restart to play';});
  finish('Tandy 1000 · DOSBox · 16-color TGA · 3-voice PSG');
  frame.focus({preventScroll:true});
 }catch(error){status.textContent='Could not start Tandy mode: '+error.message;enableButtons(true);started=false;mode=null;if(audio)audio.close();console.error(error);}
});
const codes={' ':'Space','Enter':'Enter','Escape':'Escape','Tab':'Tab','Backspace':'Backspace','-':'Minus','=':'Equal','.':'Period','Shift':'ShiftLeft'};
const special={'Escape':256,'Enter':257,'Tab':258,'Backspace':259,'ArrowRight':262,'ArrowLeft':263,'ArrowDown':264,'ArrowUp':265,' ':32,'-':45,'=':61,'.':46,'Shift':340,'Control':341,'Alt':342};
function tandyCode(k){if(k in special)return special[k];if(/^F([1-9]|1[012])$/.test(k))return 289+Number(k.slice(1));if(k.length===1&&/^[a-z0-9]$/i.test(k))return k.toUpperCase().charCodeAt(0);return 0;}
const held=new Set();
function releaseKeys(){if(tandy){for(const code of held)tandy.sendKeyEvent(code,false);}held.clear();}
function sendTandy(k,down){if(!tandy)return;const code=tandyCode(k);if(!code)return;if(down){if(held.has(code))return;held.add(code);}else held.delete(code);tandy.sendKeyEvent(code,down);}
window.addEventListener('keydown',e=>{if(mode==='tandy'&&tandy&&tandyCode(e.key)&&!e.metaKey){e.preventDefault();sendTandy(e.key,true);}},true);
window.addEventListener('keyup',e=>{if(mode==='tandy'&&tandy&&tandyCode(e.key)&&!e.metaKey){e.preventDefault();sendTandy(e.key,false);}},true);

function emitKey(k,down){
 if(mode==='tandy'){document.querySelector('#tandy-screen')?.focus({preventScroll:true});sendTandy(k,down);return;}
 const code=codes[k]||(/^F([1-9]|1[012])$/.test(k)?k:/^\d$/.test(k)?'Digit'+k:'Key'+k.toUpperCase());
 const legacy={' ':32,'Enter':13,'Escape':27,'Tab':9,'Backspace':8,'-':189,'=':187,'.':190,'Shift':16};
 const number=legacy[k]||(/^F([1-9]|1[012])$/.test(k)?111+Number(k.slice(1)):k.toUpperCase().charCodeAt(0));
 const canvas=document.querySelector('canvas');
 canvas?.focus({preventScroll:true});
 const event=new KeyboardEvent(down?'keydown':'keyup',{key:k,code,keyCode:number,which:number,bubbles:true,cancelable:true,shiftKey:k==='Shift'||keyRefs.has('Shift')});
 (canvas||window).dispatchEvent(event);
}
const pointers=new Map(),keyRefs=new Map();
function downKey(k){const count=keyRefs.get(k)||0;keyRefs.set(k,count+1);if(!count)emitKey(k,true);}
function upKey(k){const count=keyRefs.get(k)||0;if(count<=1){if(count){keyRefs.delete(k);emitKey(k,false);}}else keyRefs.set(k,count-1);}
function releasePointer(id){const p=pointers.get(id);if(!p)return;pointers.delete(id);for(const k of [...p.keys].reverse())upKey(k);if(![...pointers.values()].some(v=>v.button===p.button))delete p.button.dataset.held;}
function releaseAllTouch(){for(const id of [...pointers.keys()])releasePointer(id);}
for(const b of document.querySelectorAll('[data-key]')){
 b.addEventListener('pointerdown',e=>{
  if(!started||e.button!==0||pointers.has(e.pointerId))return;
  e.preventDefault();try{b.setPointerCapture(e.pointerId);}catch{}
  const keys=b.dataset.key==='+'?['Shift','=']:[b.dataset.key];
  pointers.set(e.pointerId,{button:b,keys});b.dataset.held='true';for(const k of keys)downKey(k);
 });
 for(const type of ['pointerup','pointercancel','lostpointercapture'])b.addEventListener(type,e=>releasePointer(e.pointerId));
 b.addEventListener('contextmenu',e=>e.preventDefault());
 // Keyboard activation or accessibility click (pointer clicks already sent).
 b.addEventListener('click',e=>{if(e.detail!==0||!started)return;const keys=b.dataset.key==='+'?['Shift','=']:[b.dataset.key];for(const k of keys)downKey(k);setTimeout(()=>{for(const k of [...keys].reverse())upKey(k);},120);});
}
window.addEventListener('pointerup',e=>releasePointer(e.pointerId));
window.addEventListener('pointercancel',e=>releasePointer(e.pointerId));
window.addEventListener('pagehide',releaseAllTouch);
window.addEventListener('orientationchange',releaseAllTouch);
document.addEventListener('visibilitychange',()=>{if(document.hidden){releaseAllTouch();releaseKeys();}});
for(const tab of document.querySelectorAll('[data-panel]'))tab.addEventListener('click',()=>{
 releaseAllTouch();for(const t of document.querySelectorAll('[data-panel]')){
  const selected=t===tab;t.setAttribute('aria-selected',String(selected));document.querySelector('#panel-'+t.dataset.panel).hidden=!selected;
 }
});
