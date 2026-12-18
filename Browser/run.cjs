const http=require('node:http'), fs=require('node:fs'), path=require('node:path');
const {spawn}=require('node:child_process');
const {WebSocketServer}=require('ws');
const root=path.dirname(__dirname), dir=path.join(root,'Saved','Browser');
fs.mkdirSync(dir,{recursive:true});
const host='127.0.0.1',port=17891,authority=host+':'+port,base='http://'+authority;
const session=path.join(dir,'session.json'),secret=require('node:crypto').randomUUID();
const engine=process.env.UE_EDITOR||'D:/UnrealEngine-5.9.0-preview-2/Engine/Binaries/Win64/UnrealEditor.exe';
const log=(...a)=>fs.appendFileSync(path.join(dir,'local.log'),new Date().toISOString()+' '+a.join(' ')+'\n');
const open=()=>{if(process.argv.includes('--open')) spawn('explorer.exe',[base+'/'],{windowsHide:true,stdio:'ignore'}).unref()};
if(process.argv.includes('--stop')){
 if(!fs.existsSync(session))return;const token=JSON.parse(fs.readFileSync(session)).secret;
 const q=http.request(base+'/stop',{method:'POST',headers:{Authorization:'Bearer '+token}},r=>{r.resume();console.log(r.statusCode);r.on('end',()=>process.exit(0))});
 q.on('error',()=>console.log('Already stopped'));q.end();return;
}
const enginePath='/engine/'+require('node:crypto').randomUUID();
let game,ue,seq=100,stopping=false;
const players=new Map(),ws=new WebSocketServer({noServer:true,maxPayload:256*1024});
function send(sock,m){if(sock?.readyState===1)sock.send(JSON.stringify(m))}
function attach(id){send(ue,{type:'playerConnected',playerId:id,sendOffer:true,dataChannel:true,sfu:false})}
const server=http.createServer((req,res)=>{
 if(req.headers.host!==authority)return res.writeHead(403).end();
 res.setHeader('Cache-Control','no-store');res.setHeader('X-Frame-Options','DENY');
 res.setHeader('Referrer-Policy','no-referrer');
 if(req.url==='/stop'&&req.method==='POST'&&req.headers.authorization==='Bearer '+secret){
  res.writeHead(200,{'Connection':'close'}).end();return setTimeout(stop,150);
 }
 if(req.method!=='GET')return res.writeHead(405).end();
 if(req.url==='/status')return res.writeHead(200,{'Content-Type':'application/json'}).end(JSON.stringify({project:'AlpineValley',engine:!!ue,players:players.size}));
 if(req.url==='/'||req.url==='/client.js'){
  const html=req.url==='/';
  res.setHeader('Content-Type',html?'text/html; charset=utf-8':'application/javascript; charset=utf-8');
  res.setHeader('Content-Security-Policy',"default-src 'self'; connect-src 'self' ws://"+authority+"; style-src 'unsafe-inline'; media-src 'self' blob:; frame-ancestors 'none'");
  return fs.readFile(path.join(__dirname,html?'index.html':'client.js'),(err,data)=>err?res.writeHead(503).end():res.end(data));
 }
 res.writeHead(404).end();
});
server.on('upgrade',(req,sock,head)=>{
 const streamer=req.url===enginePath;
 if(req.headers.host!==authority||!(streamer||req.url==='/play')||(!streamer&&req.headers.origin!==base)||(streamer&&req.headers.origin===base))return sock.destroy();
 ws.handleUpgrade(req,sock,head,s=>{
  s.on('error',e=>log('socket',e.message));
  const id=String(++seq);
  if(streamer){
   if(ue)ue.close();
   ue=s;log('UE connected');
   send(s,{type:'config',peerConnectionOptions:{iceServers:[]}});
   for(const i of players.keys())attach(i);
  }else{
   players.set(id,s);log('viewer',id);
   if(ue)attach(id);else send(s,{type:'waiting'});
  }
  s.on('message',buf=>{
   let m;try{m=JSON.parse(buf)}catch{return}
   if(!m||typeof m.type!=='string')return;
   if(streamer){
    if(m.type==='ping')return send(s,{type:'pong',time:m.time});
    if(m.type==='offer')log('offer',m.playerId);
    if(m.type==='disconnectPlayer')return players.get(String(m.playerId))?.close();
    if(['offer','iceCandidate'].includes(m.type))send(players.get(String(m.playerId)),m);
   }else if(m.type==='answer'||m.type==='iceCandidate'){
    if(m.type==='answer')log('answer',id);
    send(ue,{...m,playerId:id});
   }else if(m.type==='state')log('player',id,String(m.value).replace(/[^a-z0-9.: -]/gi,'').slice(0,90));
  });
  s.on('close',()=>{
   if(streamer&&ue===s){ue=null;log('UE disconnected'); for(const p of players.values())p.close()}
   else if(!streamer){players.delete(id);send(ue,{type:'playerDisconnected',playerId:id});log('left',id)}
  });
 });
});
function stop(){
 if(stopping)return;stopping=true;
 for(const p of ws.clients)p.terminate();
 server.close();
 if(game&&game.exitCode===null)game.kill();
 if(fs.existsSync(session)&&JSON.parse(fs.readFileSync(session)).secret===secret)fs.unlinkSync(session);
 setTimeout(()=>process.exit(),1000).unref();
}
process.on('SIGINT',stop);process.on('SIGTERM',stop);
server.on('error',async e=>{
 if(e.code==='EADDRINUSE'&&(await fetch(base+'/status').then(r=>r.json()).catch(()=>null))?.project==='AlpineValley'){open();return}
 log('bind error',e.message);process.exit(1)
});
server.listen(port,host,()=>{
 const args=[path.join(root,'Landscape.uproject'),'/Game/Maps/AlpineValley','-game','-RenderOffscreen','-windowed','-ResX=1920','-ResY=1080','-ForceRes','-unattended','-NoSplash','-NoSteam','-AudioMixer','-EnablePlugins=PixelStreaming','-DisablePlugins=Monolith,VibeUE','-PixelStreamingURL=ws://'+authority+enginePath,'-PixelStreamingWebRTCFps=90','-PixelStreamingWebRTCStartBitrate=25000000','-PixelStreamingWebRTCMaxBitrate=55000000','-PixelStreamingSignalingReconnectInterval=2','-ExecCmds=t.MaxFPS 90','-abslog='+path.join(dir,'Valley.log')];
 game=spawn(engine,args,{cwd:root,windowsHide:true,stdio:'ignore'});
 game.on('error',e=>{log('game error',e.message);stop()});
 game.on('exit',(code)=>{log('game exit',code);stop()});
 fs.writeFileSync(session,JSON.stringify({secret,server:process.pid,game:game.pid}));
 log('Started',process.pid,game.pid,base);open();
});
