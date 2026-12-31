import init,{run} from './marty_pixels_wasm32_player.js';
window.sharedState={browserFocus:true,cfg:'static-preview.toml'};
let started=false, mode=null, tandy=null, audio=null;
const start=document.querySelector('#start'), status=document.querySelector('#status'), button=document.querySelector('#run-button'), tb=document.querySelector('#tandy-button'), container=document.querySelector('#marty-canvas-container');
function enableButtons(on){button.disabled=!on;tb.disabled=!on;}
function finish(label){document.querySelector('#mode-label').textContent=label;start.hidden=true;document.querySelector('#restart-link').hidden=false;}
window.addEventListener('blur',()=>{window.sharedState.browserFocus=false;if(tandy){releaseKeys();tandy.pause();}});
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
  frame.focus();
 }catch(error){status.textContent='Could not start Tandy mode: '+error.message;enableButtons(true);started=false;mode=null;if(audio)audio.close();console.error(error);}
});
const codes={' ':'Space','Enter':'Enter','F7':'F7'};
const special={'Escape':256,'Enter':257,'Tab':258,'Backspace':259,'ArrowRight':262,'ArrowLeft':263,'ArrowDown':264,'ArrowUp':265,' ':32,'-':45,'=':61,'Shift':340,'Control':341,'Alt':342};
function tandyCode(k){if(k in special)return special[k];if(/^F([1-9]|1[012])$/.test(k))return 289+Number(k.slice(1));if(k.length===1&&/^[a-z0-9]$/i.test(k))return k.toUpperCase().charCodeAt(0);return 0;}
const held=new Set();
function releaseKeys(){if(tandy){for(const code of held)tandy.sendKeyEvent(code,false);}held.clear();}
function sendTandy(k,down){if(!tandy)return;const code=tandyCode(k);if(!code)return;if(down){if(held.has(code))return;held.add(code);}else held.delete(code);tandy.sendKeyEvent(code,down);}
window.addEventListener('keydown',e=>{if(mode==='tandy'&&tandy&&tandyCode(e.key)&&!e.metaKey){e.preventDefault();sendTandy(e.key,true);}},true);
window.addEventListener('keyup',e=>{if(mode==='tandy'&&tandy&&tandyCode(e.key)&&!e.metaKey){e.preventDefault();sendTandy(e.key,false);}},true);
function send(k,type){if(mode==='tandy'){document.querySelector('#tandy-screen')?.focus();sendTandy(k,type==='keydown');return;}const code=codes[k]||(/^\d$/.test(k)?'Digit'+k:'Key'+k.toUpperCase());let number=k===' '?32:k==='Enter'?13:k==='F7'?118:k.toUpperCase().charCodeAt(0);document.querySelector('canvas')?.focus();let event=new KeyboardEvent(type,{key:k,code,keyCode:number,which:number,bubbles:true,cancelable:true});(document.querySelector('canvas')||window).dispatchEvent(event);}
for(const b of document.querySelectorAll('[data-key]')){let pressed=false;function release(){if(!pressed)return;pressed=false;send(b.dataset.key,'keyup');}b.addEventListener('pointerdown',e=>{if(!started)return;e.preventDefault();b.setPointerCapture(e.pointerId);if(!pressed){pressed=true;send(b.dataset.key,'keydown');}});b.addEventListener('pointerup',release);b.addEventListener('pointercancel',release);b.addEventListener('lostpointercapture',release);window.addEventListener('blur',release);}
