const {chromium}=require('playwright');
const {execFileSync}=require('child_process');
const base='http://localhost:8931/yei/cheat/index.html';
const out='/home/user/wt-yei066/docs/yei/cheat/';
const cache={};
function get(url){ if(!cache[url]) cache[url]=execFileSync('curl',['-s','-A','Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120 Safari/537.36',url],{maxBuffer:1<<26}); return cache[url]; }
(async()=>{
  const b=await chromium.launch();
  for (const lang of ['en','es']) {
    const p=await b.newPage({viewport:{width:1123,height:794}});
    await p.route(/fonts\.(googleapis|gstatic)\.com/, r=>{const u=r.request().url();r.fulfill({status:200,body:get(u),contentType:u.includes('css')?'text/css':'font/woff2',headers:{'access-control-allow-origin':'*'}});});
    await p.goto(base+'?lang='+lang); await p.evaluate(()=>document.fonts.ready);
    await p.waitForTimeout(300);
    // overflow check: every element inside a sheet must stay inside it
    const bad=await p.evaluate(()=>{const r=[];document.querySelectorAll('.sheet').forEach(s=>{const sb=s.getBoundingClientRect();
      s.querySelectorAll('*').forEach(e=>{const b=e.getBoundingClientRect(); if(!b.width&&!b.height) return; if(getComputedStyle(e).display==='none')return;
        if(b.right>sb.right-30+0.5||b.bottom>sb.bottom-26+0.5||b.left<sb.left+30) r.push(s.id+' '+e.tagName+'.'+e.className+' '+Math.round(b.right-sb.right)+','+Math.round(b.bottom-sb.bottom));});
      s.querySelectorAll('td,dd,dt,th,p,h1,h2').forEach(e=>{ if(e.scrollWidth>e.clientWidth+1) r.push('clip '+s.id+' '+e.tagName+' '+e.textContent.slice(0,30));});});return r;});
    console.log(lang,'overflow:',bad.length, bad.slice(0,15));
    await p.emulateMedia({media:'print'});
    await p.pdf({path:out+'yei-cheat-'+lang+'.pdf',format:'A4',landscape:true,printBackground:true,preferCSSPageSize:true});
    await p.emulateMedia({media:'screen'});
    const ss=await p.$$('.sheet'); for (let i=0;i<ss.length;i++) await ss[i].screenshot({path:`/tmp/yei066work/cheat-${lang}-${i+1}.png`});
    await p.close();
  }
  await b.close();
})();
