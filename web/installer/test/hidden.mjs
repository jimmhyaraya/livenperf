// SPDX-License-Identifier: GPL-3.0-only
// the installer's Updater in a tab that is really hidden (headed Chromium, a second tab in front), against a simulated unit whose
// timers are its own (a worker): node web/installer/test/hidden.mjs web 400 [visible]  (xvfb and a Chromium: CHROME=path; MAX=seconds)
import {spawn} from "child_process";import http from "http";import fs from "fs";import path from "path";
const dir=process.argv[2],REQ=+process.argv[3],vis=process.argv[4]==="visible",port=9300+Math.floor(Math.random()*600);
const DEV=`
let q=[],w=null,mode="FM-1_015",t0=0,log=[];const REQ=${REQ};
const pack7=(d)=>{const o=[];let a=0,n=0;for(const b of d){a|=b<<n;n+=8;while(n>=7){o.push(a&127);a>>>=7;n-=7}}if(n)o.push(a&127);return o};
const hs=()=>{const t=[...new TextEncoder().encode(mode)];tx([0xF0,...pack7([0,0x59,0x11,0,0,0,...t,...new Array(28-t.length).fill(0)]),0xF7])};
const tx=(b)=>postMessage({midi:b});
const next=()=>{const r=q.shift();if(!r)return;w=r;t0=performance.now();const[a,l]=r;const u=[0,0x59,0x30,0,0,0,0,a&255,a>>>8&255,a>>>16&255,a>>>24&255,l&255,l>>8,0];let s=0;for(let i=6;i<14;i++)s+=u[i];u.push(~s&255);tx([0xF0,...pack7(u),0xF7])};
onmessage=(e)=>{const d=e.data;if(d[1]===0){if(d.length===10)return hs();}
 if(d[1]===0x22){const ota=mode.startsWith("ota-");q=ota?[...Array.from({length:REQ},(_,k)=>[(k%1000)*512,512]),[0xF0000000,8]]:[[0,64],[0x40,160],[0x1000,512],[0xE0000000,8]];return next();}
 if(w){log.push(performance.now()-t0);const a=w[0];w=null;if(a===0xE0000000||a===0xF0000000){const nm=a===0xE0000000?"ota-FM-1_900":"FM-1_567260";setTimeout(()=>{mode=nm;postMessage({boot:nm,log});log=[]},300);}else next();}
};`;
const html=`<!doctype html><title>t</title><script type=module>
import {Updater} from "/fm1ota.js";
const dev=new Worker(URL.createObjectURL(new Blob([${JSON.stringify(DEV)}])));
const mk=(n)=>{const id=Math.random()+"";I.clear();O.clear();for(const x of cur)x.state="disconnected";const i={id:"i"+id,name:n,state:"connected",onmidimessage:null,open:async()=>{}},o={id:"o"+id,name:n,state:"connected",open:async()=>{},send:(d)=>dev.postMessage(Array.from(d))};cur=[i,o];I.set(i.id,i);O.set(o.id,o)};
const I=new Map(),O=new Map();let cur=[];window.lat=[];
dev.onmessage=(e)=>{if(e.data.midi)cur[0].onmidimessage?.({data:Uint8Array.from(e.data.midi)});else{lat.push(e.data.log);mk(e.data.boot.startsWith("ota")?"USB MIDI Device":"FM-1")}};
mk("FM-1");window.steps=[];const T=performance.now();
window.go=()=>new Updater({inputs:I,outputs:O}).install(new Uint8Array(600000).map((_,i)=>i*7),"FM-1_567260",(k,n)=>{const l=steps.at(-1);if(l&&l[0]===k)l[2]=Math.round(performance.now()-T),l[3]=n;else steps.push([k,Math.round(performance.now()-T),0,n])}).then(r=>window.res=r,e=>window.res="ERR "+e.code);
window.ready=1</script>`;
const srv=http.createServer((q,r)=>{const u=q.url.split("?")[0];if(u==="/fm1ota.js"){r.writeHead(200,{"content-type":"text/javascript"});return r.end(fs.readFileSync(path.join(dir,"fm1ota.js")))}r.writeHead(200,{"content-type":"text/html"});r.end(u==="/t"?html:"<title>front</title>front")});
await new Promise(r=>srv.listen(0,"127.0.0.1",r));const B="http://127.0.0.1:"+srv.address().port;
const ud=fs.mkdtempSync("/tmp/hidp-");
const c=spawn("xvfb-run",["-a",process.env.CHROME||"/opt/pw-browsers/chromium","--no-sandbox","--no-first-run","--user-data-dir="+ud,"--remote-debugging-port="+port,B+"/t"],{stdio:"ignore",detached:true});
const sl=ms=>new Promise(r=>setTimeout(r,ms));let ls;for(let i=0;i<60;i++){await sl(500);try{ls=await(await fetch(`http://127.0.0.1:${port}/json`)).json();if(ls.find(x=>x.url===B+"/t"))break}catch{}}
const P=ls.find(x=>x.url===B+"/t");const ws=new WebSocket(P.webSocketDebuggerUrl);await new Promise(r=>ws.onopen=r);let n=0;const W=new Map();ws.onmessage=e=>{const m=JSON.parse(e.data);W.get(m.id)?.(m.result)};
const ev=async x=>{const i=++n;const p=new Promise(r=>W.set(i,r));ws.send(JSON.stringify({id:i,method:"Runtime.evaluate",params:{expression:x,returnByValue:true}}));return(await p).result.value};
while(!(await ev("window.ready")))await sl(200);
await ev("window.go(),1");await sl(1500);
if(!vis)await fetch(`http://127.0.0.1:${port}/json/new?${B}/front`,{method:"PUT"});
const t=Date.now(),max=(+process.env.MAX||110)*1000;let last;
while(Date.now()-t<max){await sl(1000);if(await ev("window.res"))break;}
console.log("estado",await ev("document.visibilityState"),"| resultado",await ev("window.res"),"|",Math.round((Date.now()-t)/1000)+"s","| pasos",await ev("JSON.stringify(steps)"));
console.log("espera del equipo por respuesta (ms): med/max",await ev("JSON.stringify(lat.map(l=>{const s=[...l].sort((a,b)=>a-b);return[l.length,Math.round(s[s.length>>1]),Math.round(s.at(-1))]}))"));
process.kill(-c.pid);srv.close();process.exit(0);
