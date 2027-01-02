(()=>{'use strict';
const $=id=>document.getElementById(id);
const decks={A:{audio:new Audio(),cue:0,volume:.8,track:null,bpm:128,hot:[],eqHigh:0,eqLow:0,filter:127},B:{audio:new Audio(),cue:0,volume:.8,track:null,bpm:128,hot:[],eqHigh:0,eqLow:0,filter:127}};
let pickerTarget='A',library=[],mediaRecorder=null,recordChunks=[],recordDestination=null,acidTimer=null,acidStep=0,audioCtx=null,lastStatus=0,learnAction=null,midiRunningStatus=0;
function ensureCtx(){if(!audioCtx){audioCtx=new(window.AudioContext||window.webkitAudioContext)();if(nativeUsbOutputs.length)routeUsbSink(nativeUsbOutputs[0].name)}return audioCtx}
function ensureDeckGraph(k){const d=decks[k];if(!d.source){const ctx=ensureCtx();d.source=ctx.createMediaElementSource(d.audio);d.high=ctx.createBiquadFilter();d.high.type='highshelf';d.high.frequency.value=5000;d.low=ctx.createBiquadFilter();d.low.type='lowshelf';d.low.frequency.value=180;d.filter=ctx.createBiquadFilter();d.filter.type='lowpass';d.gain=ctx.createGain();d.source.connect(d.low);d.low.connect(d.high);d.high.connect(d.filter);d.filter.connect(d.gain);d.gain.connect(ctx.destination);updateMix()}return d.gain}
function updateMix(){const x=+$('cross').value/100,m=+$('master').value;['A','B'].forEach(k=>{const d=decks[k];if(d.gain)d.gain.gain.setTargetAtTime(d.volume*(k==='A'?Math.cos(x*Math.PI/2):Math.sin(x*Math.PI/2))*m,ensureCtx().currentTime,.015)})}
function drawWave(k){const c=$('wave'+k),ctx=c.getContext('2d'),d=decks[k];c.width=c.clientWidth*devicePixelRatio;c.height=72*devicePixelRatio;ctx.fillStyle='#08111e';ctx.fillRect(0,0,c.width,c.height);ctx.strokeStyle=k==='A'?'#29dce8':'#e6a34a';ctx.lineWidth=1.2*devicePixelRatio;ctx.beginPath();for(let x=0;x<c.width;x++){const y=c.height/2+(Math.sin(x*.035)*.23+Math.sin(x*.011)*.18)*c.height*.35;ctx.moveTo(x,y);ctx.lineTo(x,y+Math.sin(x*.07)*c.height*.12)}ctx.stroke()}
function fmt(s){return String(Math.floor(s/60)).padStart(2,'0')+':'+String(Math.floor(s%60)).padStart(2,'0')}
function loadFile(file,k){const d=decks[k];if(d.track?.url)URL.revokeObjectURL(d.track.url);d.track={file,url:URL.createObjectURL(file)};d.audio.src=d.track.url;d.audio.load();$('name'+k).textContent=file.name;drawWave(k)}
function selectFile(k){pickerTarget=k;$('audioPicker').click()}
function play(k){const d=decks[k];if(!d.track){selectFile(k);return}ensureDeckGraph(k);ensureCtx().resume();if(d.audio.paused)d.audio.play();else d.audio.pause()}
function cue(k){const d=decks[k];if(!d.track)return;if(!d.audio.paused){d.audio.pause();d.audio.currentTime=d.cue}else{d.audio.currentTime=d.cue;d.audio.play()}}
function sync(k){const other=decks[k==='A'?'B':'A'],d=decks[k];if(!d.track||!other.track)return;d.audio.currentTime=other.audio.currentTime;d.audio.playbackRate=Math.max(.5,Math.min(2,other.audio.playbackRate*other.bpm/d.bpm))}
function setPitch(k,v){decks[k].audio.playbackRate=1+(v/100)}
function setChannelVolume(k,v){decks[k].volume=Math.max(0,Math.min(1,v/127));updateMix()}
function setEQ(k,which,v){const d=decks[k];ensureDeckGraph(k);if(which==='high'){d.eqHigh=(v-64)*.35;d.high.gain.setTargetAtTime(d.eqHigh,ensureCtx().currentTime,.02)}else if(which==='low'){d.eqLow=(v-64)*.35;d.low.gain.setTargetAtTime(d.eqLow,ensureCtx().currentTime,.02)}else{d.filterValue=v;d.filter.frequency.setTargetAtTime(120+Math.pow(v/127,2)*12000,ensureCtx().currentTime,.02)}}
function jog(k,v){const d=decks[k];if(!d.track||!Number.isFinite(d.audio.duration))return;let delta=v>63?v-128:v;if(Math.abs(delta)>0)d.audio.currentTime=Math.max(0,Math.min(d.audio.duration,d.audio.currentTime+delta*.012))}
function pad(k,n){const d=decks[k];if(n<4){if(d.audio.duration){if(d.hot[n]!=null)d.audio.currentTime=d.hot[n];else d.hot[n]=d.audio.currentTime}}}
function midiAction(status,n,v){const kind=status&0xf0,ch=status&15;const deck=ch===1?'B':'A';if(learnAction){window.__midiLearned={action:learnAction,status:status,note:n};$('midiLast').textContent='MIDI LEARN '+learnAction+' ← '+status+':'+n;learnAction=null;return}
if(kind===0x90||kind===0x80){const down=kind===0x90&&v>0;if(!down)return;
if(ch===0||ch===1){const k=deck;if(n===0)play(k);else if(n===1)cue(k);else if(n===2)sync(k);else if(n===6)djJogTouch[k]=true;else if(n>=20&&n<=23)pad(k,n-20);else if(n===27)cue(k)}
else if(ch===4||ch===5){const k=ch===4?'A':'B';if(n>=20&&n<=23)pad(k,n-20)}
else if(ch===15){if(n===0)play('A');if(n===1)play('B');if(n===2)sync('A');if(n===3)sync('B');if(n===40)selectFile('A');if(n===41)selectFile('B');if(n===42)browse(0);if(n===43)browse(127)}
return}
if(kind===0xb0){if(ch===15){if(n===8){$('cross').value=v/127*100;updateMix()}else if(n===10){$('master').value=v/127;updateMix()}else if(n===14){browse(v)}return}
if(ch===0||ch===1){const k=deck;if(n===6)jog(k,v);else if(n===9)setPitch(k,(v/127*16)-8);else if(n===23)setChannelVolume(k,v);else if(n===24)setEQ(k,'high',v);else if(n===25)setEQ(k,'low',v);else if(n===28)setChannelVolume(k,v);else if(n===26)setEQ(k,'filter',v);return}}
if(kind===0xe0&&(ch===0||ch===1)){const raw=(v<<7)|n;setPitch(deck,((raw-8192)/8192)*8)}
}
const djJogTouch={A:false,B:false};
function browse(v){const items=[...$('library').querySelectorAll('.trackitem')];if(!items.length)return;const idx=Math.max(0,Math.min(items.length-1,Math.round(v/127*(items.length-1))));items[idx].scrollIntoView({block:'nearest'})}
function parseMidi(bytes){let i=0;while(i<bytes.length){let s=bytes[i]&255;if(s&128){midiRunningStatus=s;i++}else s=midiRunningStatus;if(!s)break;if(s>=0xf0){if(s===0xf0){while(i<bytes.length&&bytes[i]<0xf8)i++}else i++;continue}const type=s&0xf0,len=(type===0xc0||type===0xd0)?1:2;if(i+len>bytes.length)break;const a=bytes[i++]&127,b=len===2?(bytes[i++]&127):0;const ch=(s&15)+1,type=s&240,kind=type===0x90?'NOTE':type===0x80?'OFF':type===0xb0?'CC':type===0xe0?'PITCH':'MIDI';$('midiLast').textContent='MIDI IN: CH'+ch+' '+kind+' 0x'+a.toString(16).padStart(2,'0').toUpperCase()+' VAL '+b;midiAction(s,a,b)}}
window.onNativeMidiStatus=(s,n=0)=>{$('midiStatus').textContent=n>0?'MIDI: '+n+' DEV':'MIDI: '+s};
window.onNativeUsbPermission=s=>{$('usbPermission').textContent='USB: '+s};
let nativeUsbOutputs=[];
async function routeUsbSink(preferredName=''){
 if(!audioCtx||typeof audioCtx.setSinkId!=='function'||!navigator.mediaDevices?.enumerateDevices)return false;
 try{
  const devices=await navigator.mediaDevices.enumerateDevices();
  const outs=devices.filter(d=>d.kind==='audiooutput');
  const norm=s=>(s||'').toLowerCase();
  const match=outs.find(d=>preferredName&&norm(d.label).includes(norm(preferredName)))||
    outs.find(d=>/usb|numark|party mix/i.test(d.label));
  if(!match)return false;
  await audioCtx.setSinkId(match.deviceId);
  $('audioStatus').textContent='AUDIO USB: '+(match.label||preferredName)+' · WEBVIEW';
  return true;
 }catch(e){return false}
}
window.onNativeAudioStatus=(s,count=0,channels=0,selectedId=-1)=>{
 $('audioStatus').textContent=s;
 if(window.ArecsonAudio){
  nativeUsbOutputs=JSON.parse(ArecsonAudio.getOutputs()||'[]');
  const sel=$('audioOutput'),old=String(selectedId>=0?selectedId:sel.value);
  sel.innerHTML='<option value="">Salida automática</option>';
  nativeUsbOutputs.forEach(d=>{const o=document.createElement('option');o.value=d.id;o.textContent=d.name+' ('+(d.channels||[]).join('/')+' ch)';sel.append(o)});
  if([...sel.options].some(o=>o.value===old))sel.value=old;
  if(count>0&&!sel.value){sel.value=String(nativeUsbOutputs[0].id);ArecsonAudio.selectUsb(Number(sel.value));routeUsbSink(nativeUsbOutputs[0].name);}
 }
};
window.onNativeAudioRoute=s=>{$('audioStatus').textContent='AUDIO: '+s};
$('audioOutput').onchange=async()=>{
 const id=Number($('audioOutput').value);
 const chosen=nativeUsbOutputs.find(d=>d.id===id);
 if(chosen&&window.ArecsonAudio)ArecsonAudio.selectUsb(id);
 if(chosen){
  const ok=await routeUsbSink(chosen.name);
  if(!ok)$('audioStatus').textContent='USB DETECTADO · WEBVIEW SIN setSinkId; RUTA MULTIMEDIA NO CONFIRMADA';
 }
};

window.onNativeMidiMessage=(data,timestamp)=>{if(!Array.isArray(data))return;parseMidi(data.map(x=>x&255))};
window.startMidiLearn=action=>{learnAction=action;$('midiLast').textContent='MIDI LEARN: pulsa '+action};
$('midiConnect').onclick=()=>{if(window.ArecsonNative)ArecsonNative.scanDevices();else $('midiStatus').textContent='MIDI NATIVO NO DISPONIBLE'};
$('loadA').onclick=()=>selectFile('A');$('loadB').onclick=()=>selectFile('B');$('addTracks').onclick=()=>{pickerTarget='library';$('audioPicker').click()};
$('audioPicker').onchange=e=>{const files=[...e.target.files];if(!files.length)return;if(pickerTarget==='A'||pickerTarget==='B'){loadFile(files[0],pickerTarget);pickerTarget='library'}files.forEach(f=>{if(!library.some(t=>t.name===f.name&&t.size===f.size))library.push({file:f,name:f.name,size:f.size,bpm:128,url:null})});renderLibrary();e.target.value=''};
function renderLibrary(){const root=$('library');root.innerHTML='';library.sort((a,b)=>a.bpm-b.bpm);if(!library.length){root.innerHTML='<p class="empty">Todavía no hay canciones cargadas.</p>';return}library.forEach(t=>{const el=document.createElement('div');el.className='trackitem';el.style.borderLeftColor=t.bpm<110?'#42a5ff':t.bpm<125?'#36d6a0':t.bpm<135?'#f0c44f':'#e879f9';const info=document.createElement('div'),title=document.createElement('strong'),meta=document.createElement('small');title.textContent=t.name;meta.textContent=t.bpm.toFixed(1)+' BPM · '+(t.size/1048576).toFixed(1)+' MB';info.append(title,meta);const actions=document.createElement('div');const edit=document.createElement('button');edit.textContent='BPM';edit.onclick=()=>{const value=Number(prompt('BPM de '+t.name,t.bpm));if(Number.isFinite(value)&&value>=40&&value<=240){t.bpm=value;renderLibrary()}};actions.append(edit);['A','B'].forEach(k=>{const b=document.createElement('button');b.textContent='→ '+k;b.onclick=()=>loadFile(t.file,k);actions.append(b)});el.append(info,actions);root.append(el)})}
['A','B'].forEach(k=>{const d=decks[k];$('play'+k).onclick=()=>play(k);$('cue'+k).onclick=()=>cue(k);$('sync'+k).onclick=()=>sync(k);$('pitch'+k).oninput=e=>setPitch(k,+e.target.value);$('volume'+k).oninput=e=>{d.volume=+e.target.value/100;updateMix()};$('high'+k).oninput=e=>setEQ(k,'high',+e.target.value);$('low'+k).oninput=e=>setEQ(k,'low',+e.target.value);$('filter'+k).oninput=e=>setEQ(k,'filter',+e.target.value);d.audio.ontimeupdate=()=>{$('time'+k).textContent=fmt(d.audio.currentTime)};d.audio.onplay=()=>$('play'+k).textContent='Ⅱ';d.audio.onpause=()=>$('play'+k).textContent='▶';});
$('cross').oninput=updateMix;$('master').oninput=updateMix;
document.querySelectorAll('[data-pad]').forEach(b=>b.onclick=()=>pad(b.dataset.deck,+b.dataset.pad));
$('browsePrev').onclick=()=>browse(0);$('browseNext').onclick=()=>browse(127);
document.querySelectorAll('.nav').forEach(b=>b.onclick=()=>{document.querySelectorAll('.nav,.tab').forEach(x=>x.classList.remove('active'));b.classList.add('active');$('tab-'+b.dataset.tab).classList.add('active');if(b.dataset.tab==='cabina'){drawWave('A');drawWave('B')}});
$('record').onclick=async()=>{try{if(mediaRecorder?.state==='recording'){mediaRecorder.stop();$('record').textContent='● GRABAR SESIÓN';return}const ctx=ensureCtx();await ctx.resume();recordDestination=ctx.createMediaStreamDestination();['A','B'].forEach(k=>ensureDeckGraph(k).connect(recordDestination));recordChunks=[];mediaRecorder=new MediaRecorder(recordDestination.stream);mediaRecorder.ondataavailable=e=>{if(e.data.size)recordChunks.push(e.data)};mediaRecorder.onstop=async()=>{const blob=new Blob(recordChunks,{type:mediaRecorder.mimeType||'audio/webm'}),buf=await blob.arrayBuffer(),bytes=new Uint8Array(buf);let binary='';for(let i=0;i<bytes.length;i+=0x8000)binary+=String.fromCharCode(...bytes.subarray(i,i+0x8000));if(window.ArecsonNative)ArecsonNative.saveRecording(btoa(binary),'ARECSON-'+Date.now()+'.webm');else{const a=document.createElement('a');a.href=URL.createObjectURL(blob);a.download='ARECSON-session.webm';a.click()}if(recordDestination){['A','B'].forEach(k=>{try{decks[k].gain.disconnect(recordDestination)}catch(_){}});recordDestination=null}};mediaRecorder.start();$('record').textContent='■ DETENER GRABACIÓN'}catch(e){$('record').textContent='ERROR DE GRABACIÓN'}};
for(let i=0;i<16;i++){const b=document.createElement('button');b.className='step';b.textContent=i+1;b.onclick=()=>b.classList.toggle('on');$('steps').append(b)}
function acidTick(){const steps=[...document.querySelectorAll('.step')];steps.forEach((b,i)=>b.classList.toggle('current',i===acidStep));if(steps[acidStep].classList.contains('on')){const ctx=ensureCtx(),osc=ctx.createOscillator(),filter=ctx.createBiquadFilter(),gain=ctx.createGain();osc.type=$('waveType').value;osc.frequency.value=110*Math.pow(2,Math.floor(Math.random()*12)/12);filter.type='lowpass';filter.frequency.value=+$('cutoff').value;filter.Q.value=+$('resonance').value;gain.gain.setValueAtTime(.0001,ctx.currentTime);gain.gain.exponentialRampToValueAtTime(.22,ctx.currentTime+.008);gain.gain.exponentialRampToValueAtTime(.0001,ctx.currentTime+(+$('decay').value/1000));osc.connect(filter);filter.connect(gain);gain.connect(ctx.destination);osc.start();osc.stop(ctx.currentTime+1)}acidStep=(acidStep+1)%16}
$('acidPlay').onclick=async()=>{if(acidTimer)clearInterval(acidTimer);await ensureCtx().resume();acidStep=0;acidTimer=setInterval(acidTick,60000/128/4)};$('acidStop').onclick=()=>{if(acidTimer)clearInterval(acidTimer);acidTimer=null;document.querySelectorAll('.step').forEach(b=>b.classList.remove('current'))};
if(window.ArecsonAudio)ArecsonAudio.scan();if(window.ArecsonUsb)ArecsonUsb.scan();if(window.ArecsonNative)ArecsonNative.scanDevices();drawWave('A');drawWave('B');window.addEventListener('resize',()=>{drawWave('A');drawWave('B')});
})();