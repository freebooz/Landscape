'use strict';
const q=s=>document.querySelector(s),video=q('video'),loading=q('#load'),msg=q('#msg'),body=document.body;
let pc,dc,ws,hide,drag,connected=false;
function hud(ms=5000){body.classList.remove('quiet');clearTimeout(hide);hide=setTimeout(()=>body.classList.add('quiet'),ms)}
function send(data){if(ws?.readyState===1)ws.send(JSON.stringify(data))}
function state(value){send({type:'state',value})}
function bytes(...values){if(dc?.readyState==='open')dc.send(Uint8Array.from(values))}
const active=new Set(),keys={KeyW:87,KeyA:65,KeyS:83,KeyD:68,Space:32,ArrowUp:87,ArrowDown:83,ArrowLeft:65,ArrowRight:68};
function release(){
 for(const k of active)bytes(61,k);
 active.clear();drag=null;bytes(71);
}
function key(e){
 if(e.ctrlKey||e.altKey||e.metaKey)return;
 if(e.code==='KeyH'){hud(8000);return}
 const k=keys[e.code];if(!k||dc?.readyState!=='open')return;
 e.preventDefault();
 if(e.type==='keydown'){
  if(active.has(k))return;
  bytes(70);bytes(60,k,0);active.add(k);
  clearTimeout(hide);body.classList.add('quiet');
 }else{bytes(61,k);active.delete(k)}
}
addEventListener('keydown',key);addEventListener('keyup',key);
addEventListener('blur',release);addEventListener('pagehide',release);
document.addEventListener('visibilitychange',()=>{if(document.hidden)release();else bytes(0)});
video.onpointerdown=e=>{
 video.focus();video.setPointerCapture(e.pointerId);drag={x:e.clientX,y:e.clientY};bytes(70);
};
video.onpointermove=e=>{
 if(!drag){hud(3000);return}
 const w=Math.min(video.clientWidth,video.clientHeight*16/9),h=w*9/16;
 const b=new DataView(new ArrayBuffer(9));b.setUint8(0,74);
 const clamp=v=>Math.max(0,Math.min(65535,v));
 b.setUint16(1,clamp(65535*((e.clientX-innerWidth/2)/w+.5)),true);
 b.setUint16(3,clamp(65535*((e.clientY-innerHeight/2)/h+.5)),true);
 const delta=(d,size)=>Math.max(-32767,Math.min(32767,Math.round(32767*d/size)));
 b.setInt16(5,delta(e.clientX-drag.x,w),true);b.setInt16(7,delta(e.clientY-drag.y,h),true);
 drag={x:e.clientX,y:e.clientY};if(dc?.readyState==='open')dc.send(b.buffer);
};
video.onlostpointercapture=()=>{drag=null};video.oncontextmenu=e=>e.preventDefault();
q('#sound').onclick=e=>{video.muted=!video.muted;e.currentTarget.setAttribute('aria-pressed',!video.muted);video.play();video.focus();hud()};
q('#full').onclick=async()=>{try{if(document.fullscreenElement)await document.exitFullscreen();else await document.documentElement.requestFullscreen()}finally{video.focus();hud()}};
function boot(){
 const socket=ws=new WebSocket('ws://'+location.host+'/play');
 const rtc=pc=new RTCPeerConnection({iceServers:[]});
 const stream=new MediaStream();video.srcObject=stream;
 const pending=[];let remote=false;
 const timer=setTimeout(()=>{if(!connected&&socket.readyState===1&&remote)socket.close()},22000);
 socket.onclose=()=>{
  clearTimeout(timer);connected=false;release();rtc.close();dc=null;
  loading.hidden=false;body.className='wait';msg.textContent='连接已断开，正在重连…';setTimeout(boot,1800)
 };
 rtc.onconnectionstatechange=()=>{
  if(rtc!==pc)return;state(rtc.connectionState);
  if(rtc.connectionState==='failed')socket.close()
 };
 rtc.onicecandidate=e=>{if(e.candidate&&rtc===pc){const c=e.candidate.toJSON();c.sdpMlineIndex=c.sdpMLineIndex;send({type:'iceCandidate',candidate:c})}};
 rtc.ontrack=e=>{stream.addTrack(e.track);video.play().catch(()=>{})};
 rtc.ondatachannel=e=>{
  dc=e.channel;dc.binaryType='arraybuffer';
  dc.onopen=()=>{bytes(1);bytes(0);bytes(70);state('controls ready')};
 };
 socket.onmessage=async e=>{
  try{
   const m=JSON.parse(e.data);
   if(m.type==='waiting'){msg.textContent='正在载入竹林场景…';return}
   if(m.type==='iceCandidate'){
    if(remote)await rtc.addIceCandidate(m.candidate);else pending.push(m.candidate);return
   }
   if(m.type==='offer'){
    msg.textContent='正在连接实时画面…';
    await rtc.setRemoteDescription({type:'offer',sdp:m.sdp});
    const answer=await rtc.createAnswer();await rtc.setLocalDescription(answer);
    send({type:'answer',sdp:rtc.localDescription.sdp});remote=true;
    for(const c of pending)await rtc.addIceCandidate(c);
   }
  }catch(err){state(err.name+' '+err.message);if(!remote) socket.close()}
 };
}
video.onplaying=()=>{
 connected=true;loading.hidden=true;body.className='';hud(8500);video.focus();
 state('playing '+video.videoWidth+'x'+video.videoHeight)
};
let prev=0,then=performance.now();
setInterval(()=>{
 const now=performance.now(),n=video.getVideoPlaybackQuality().totalVideoFrames;
 if(connected&&n>prev)q('#status').textContent=video.videoHeight+'p · '+Math.round((n-prev)*1000/(now-then))+' FPS';
 prev=n;then=now
},2000);
boot();
