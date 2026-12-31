(()=>{'use strict';
const $=id=>document.getElementById(id);
const decks={A:{audio:$('audioA'),cue:0,loop:0,vol:.8,ctx:null,eq:[],filter:null},B:{audio:$('audioB'),cue:0,loop:0,vol:.8,ctx:null,eq:[],filter:null}};
const fmt=s=>{if(!Number.isFinite(s))return'00:00.0';const m=Math.floor(s/60),sec=(s%60).toFixed(1);return String(m).padStart(2,'0')+':'+String(sec).padStart(4,'0')};
function ensureAudio(k){const d=decks[k];if(d.ctx)return;const Ctx=window.AudioContext||window.webkitAudioContext;if(!Ctx)return;d.ctx=new Ctx();const source=d.ctx.createMediaElementSource(d.audio);let prev=source;[100,1000,10000].forEach(freq=>{const f=d.ctx.createBiquadFilter();f.type='peaking';f.frequency.value=freq;f.Q.value=1;d.eq.push(f);prev.connect(f);prev=f});d.filter=d.ctx.createBiquadFilter();d.filter.type='lowpass';d.filter.frequency.value=22000;prev.connect(d.filter);d.filter.connect(d.ctx.destination);applyEQ(k)}
function applyEQ(k){const d=decks[k];if(!d.ctx)return;['low','mid','high'].forEach((band,i)=>d.eq[i].gain.value=+$(band+k).value);const v=+$('filter'+k).value;if(v===0){d.filter.type='lowpass';d.filter.frequency.value=22000;$('filter'+k+'Val').textContent='OFF'}else if(v<0){d.filter.type='lowpass';d.filter.frequency.value=Math.max(180,22000*Math.pow(180/22000,-v/100));$('filter'+k+'Val').textContent='LOW PASS'}else{d.filter.type='highpass';d.filter.frequency.value=Math.max(80,180*Math.pow(22000/180,v/100));$('filter'+k+'Val').textContent='HIGH PASS'}}
function updateMix(){const x=+$('crossfader').value/100;for(const[k,d]of Object.entries(decks)){const pan=k==='A'?Math.cos(x*Math.PI/2):Math.sin(x*Math.PI/2);d.audio.volume=Math.max(0,Math.min(1,d.vol*pan*+$('masterVol').value))}$('masterVal').textContent=Math.round(+$('masterVol').value*100)+'%'}
function update(k){const d=decks[k],a=d.audio;if(!a.duration)return;$('time'+k).textContent=fmt(a.currentTime);$('duration'+k).textContent=fmt(a.duration);$('seek'+k).value=Math.round(a.currentTime/a.duration*1000);if(d.loop&&a.currentTime>=d.loopEnd)a.currentTime=d.loopStart}
for(const k of ['A','B']){const d=decks[k],a=d.audio;
$('file'+k).addEventListener('change',e=>{const f=e.target.files[0];if(!f)return;a.src=URL.createObjectURL(f);$('name'+k).textContent=f.name;$('meta'+k).textContent=(f.type||'Audio')+' · '+(f.size/1048576).toFixed(1)+' MB';a.load();d.cue=0});
a.addEventListener('loadedmetadata',()=>{$('duration'+k).textContent=fmt(a.duration);$('audioStatus').textContent='TRACK READY'});a.addEventListener('timeupdate',()=>update(k));
a.addEventListener('play',()=>{$('play'+k).textContent='Ⅱ PAUSE';document.querySelector('[data-deck="'+k+'"] .disc').classList.add('playing')});a.addEventListener('pause',()=>{$('play'+k).textContent='▶ PLAY';document.querySelector('[data-deck="'+k+'"] .disc').classList.remove('playing')});
$('play'+k).onclick=async()=>{if(!a.src){$('file'+k).click();return}ensureAudio(k);if(d.ctx&&d.ctx.state==='suspended')await d.ctx.resume();if(a.paused)a.play().catch(()=>{});else a.pause()};
$('cue'+k).onclick=()=>{if(!a.src)return;if(!a.paused){a.pause();a.currentTime=d.cue}else{a.currentTime=d.cue;a.play().catch(()=>{})}};
$('setCue'+k).onclick=()=>{d.cue=a.currentTime;$('setCue'+k).textContent='CUE SAVED · '+fmt(d.cue)};
$('stop'+k).onclick=()=>{a.pause();a.currentTime=0};$('seek'+k).oninput=e=>{if(a.duration)a.currentTime=(+e.target.value/1000)*a.duration};
$('vol'+k).oninput=e=>{d.vol=+e.target.value;$('vol'+k+'Val').textContent=Math.round(d.vol*100)+'%';updateMix()};
$('pitch'+k).oninput=e=>{const p=+e.target.value;a.playbackRate=1+p/100;$('pitch'+k+'Val').textContent=(p>0?'+':'')+p.toFixed(1)+'%'};
['low','mid','high','filter'].forEach(id=>$(id+k).addEventListener('input',()=>{ensureAudio(k);applyEQ(k)}));
$('minus'+k).onclick=()=>changeBpm(k,-.1);$('plus'+k).onclick=()=>changeBpm(k,.1)}
function changeBpm(k,v){const el=$('bpm'+k);el.value=Math.max(60,Math.min(200,+el.value+v)).toFixed(1);showBpm()}
function showBpm(){$('mixBpm').textContent='MIX BPM · '+((+$('bpmA').value+ +$('bpmB').value)/2).toFixed(1)}
['bpmA','bpmB'].forEach(id=>$(id).addEventListener('change',showBpm));
document.querySelectorAll('[data-loop]').forEach(b=>b.onclick=()=>{const d=decks[b.dataset.deck],a=d.audio,n=+b.dataset.loop;if(!a.duration)return;if(!n){d.loop=0;return}const bpm=+$('bpm'+b.dataset.deck).value;d.loopStart=a.currentTime;d.loopEnd=d.loopStart+n*60/bpm;d.loop=n;a.currentTime=d.loopStart});
$('crossfader').oninput=updateMix;$('masterVol').oninput=updateMix;updateMix();let midi=null;
$('midiConnect').onclick=async()=>{if(!navigator.requestMIDIAccess){$('midiStatus').textContent='MIDI NEEDS CHROMIUM';return}try{midi=await navigator.requestMIDIAccess();midi.onstatechange=refreshMidi;refreshMidi();for(const input of midi.inputs.values())input.onmidimessage=onMidi}catch(e){$('midiStatus').textContent='MIDI PERMISSION DENIED'}};
function refreshMidi(){$('midiStatus').textContent=[...midi.inputs.values()].map(i=>i.name||'MIDI DEVICE').join(', ').toUpperCase()||'NO MIDI DEVICE'}
function onMidi(e){const[s,n,v]=e.data;if((s&240)===144&&v>0){if(n===0)$('playA').click();if(n===1)$('playB').click();if(n===2)$('cueA').click();if(n===3)$('cueB').click()}if((s&240)===176){if(n===12){$('crossfader').value=Math.round(v/127*100);updateMix()}if(n===10||n===11){const k=n===10?'A':'B';decks[k].vol=v/127;$('vol'+k).value=decks[k].vol;$('vol'+k+'Val').textContent=Math.round(decks[k].vol*100)+'%';updateMix()}}}
})();