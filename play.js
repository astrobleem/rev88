import init,{run} from './marty_pixels_wasm32_player.js';
window.sharedState={browserFocus:true,cfg:'rev88.toml'};
let started=false;
const start=document.querySelector('#start'), status=document.querySelector('#status'), button=document.querySelector('#run-button');
window.addEventListener('blur',()=>{window.sharedState.browserFocus=false});
window.addEventListener('focus',()=>{window.sharedState.browserFocus=true});
button.addEventListener('click',async()=>{if(started)return;button.disabled=true;status.textContent='Starting the IBM XT…';try{await init();started=true;run(window.sharedState.cfg);start.hidden=true;}catch(error){status.textContent='Could not start: '+error.message;button.disabled=false;started=false;console.error(error);}});
const codes={' ':'Space','Enter':'Enter','F7':'F7'};
function send(k,type){const code=codes[k]||'Key'+k.toUpperCase();let number=k===' '?32:k==='Enter'?13:k==='F7'?118:k.toUpperCase().charCodeAt(0);document.querySelector('canvas')?.focus();let event=new KeyboardEvent(type,{key:k,code,keyCode:number,which:number,bubbles:true,cancelable:true});(document.querySelector('canvas')||window).dispatchEvent(event);}
for(const b of document.querySelectorAll('[data-key]')){let pressed=false;function release(){if(!pressed)return;pressed=false;send(b.dataset.key,'keyup');}b.addEventListener('pointerdown',e=>{if(!started)return;e.preventDefault();b.setPointerCapture(e.pointerId);if(!pressed){pressed=true;send(b.dataset.key,'keydown');}});b.addEventListener('pointerup',release);b.addEventListener('pointercancel',release);b.addEventListener('lostpointercapture',release);window.addEventListener('blur',release);}
