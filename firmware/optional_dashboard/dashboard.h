#pragma once
/*
  SonicGuard live dashboard for the ESP32 (offline, no internet needed).
  Join Wi-Fi "SonicGuard" (password sonicguard123), then open http://192.168.4.1
  Add it to your sketch with 3 lines (see the instructions):
    #include "dashboard.h"                         // after #include <SonicGuard_inferencing.h>
    dashboardBegin();                              // at the end of setup()
    dashboardUpdate((int)confirmed, result, peak); // in loop(), after the status is decided
*/
#include <WiFi.h>
#include <WebServer.h>

#define DASH_SSID "SonicGuard"
#define DASH_PASS "sonicguard123"

static const char DASH_HTML[] PROGMEM = R"DASH(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>SonicGuard - Live</title>
<style>
:root{--bg:#F3F2ED;--card:#fff;--ink:#141412;--mut:#8B8A82;--bd:#DEDBD1;--red:#C6402F;--amb:#C98A1B;--grn:#2F7D4F;
--sans:'Space Grotesk','Segoe UI',system-ui,sans-serif;--mono:'JetBrains Mono',ui-monospace,Consolas,monospace}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font-family:var(--sans);-webkit-font-smoothing:antialiased}
.wrap{max-width:1100px;margin:0 auto;padding:0 20px 50px}
nav{display:flex;justify-content:space-between;align-items:center;padding:22px 0;border-bottom:1px solid var(--bd);margin-bottom:40px;gap:10px;flex-wrap:wrap}
.logo{font-weight:700;font-size:19px;display:flex;align-items:center;gap:9px}
.dot{width:8px;height:8px;border-radius:50%;background:var(--mut)}.dot.on{background:var(--grn)}
.badge{font:500 12px var(--mono);color:var(--mut);border:1px solid var(--bd);border-radius:20px;padding:5px 11px}
.badge.demo{color:var(--red);border-color:var(--red)}
.hero{display:grid;grid-template-columns:1fr 300px;gap:24px;margin-bottom:34px}
h1{font-size:clamp(52px,10vw,112px);line-height:.95;letter-spacing:-.02em;margin:0;transition:color .4s}
.sub{font-size:clamp(22px,3.4vw,38px);font-weight:600;color:var(--mut);margin-top:8px}
.srow{margin-bottom:14px}.stop{display:flex;justify-content:space-between;font-weight:600;font-size:14px}
.sval{font-family:var(--mono);color:var(--mut);font-weight:500}
.gauge{position:relative;height:3px;background:var(--bd);border-radius:2px;margin-top:7px}
.fill{position:absolute;left:0;top:0;height:100%;width:0;background:var(--ink);border-radius:2px;transition:width .5s,background .4s}
.fill.risk{background:var(--red)}.tick{position:absolute;left:80%;top:-3px;bottom:-3px;width:1px;background:var(--mut)}
.hint{font-size:11px;color:var(--mut);margin-top:4px}
.signals{display:grid;grid-template-columns:1fr 1.3fr 1fr;gap:14px;margin-bottom:34px}
.card{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:18px}
.lab{font-size:11.5px;color:var(--mut);margin-bottom:10px}
.hb{display:flex;align-items:center;gap:14px}.ring{width:64px;height:64px}
.ring circle{fill:none;stroke-width:6}.ring .t{stroke:var(--bd)}
.ring .v{stroke:var(--ink);stroke-linecap:round;transform:rotate(-90deg);transform-origin:50% 50%;transition:stroke-dasharray .6s,stroke .4s}
.num{font-weight:700;font-size:28px}.tag{font-size:13px;color:var(--mut)}
.big{font-weight:600;font-size:21px;line-height:1.35}.big .g{display:block;margin-top:6px;font-size:14px;font-weight:500;color:var(--mut)}
.sr{display:flex;justify-content:space-between;font-size:14px;font-weight:500;padding:5px 0;border-bottom:1px solid var(--bd)}
.sr:last-child{border:0}.sr span:last-child{font-family:var(--mono);color:var(--mut);font-size:13px}
.msg{font-size:24px;font-weight:600;line-height:1.35;max-width:62ch;margin-bottom:34px}.msg .g{color:var(--mut);font-weight:500}
.panel{margin-bottom:30px}.panel h2{font-size:15px;margin:0 0 10px}
#chart{width:100%;height:140px;display:block;background:var(--card);border:1px solid var(--bd);border-radius:14px}
#log{background:var(--card);border:1px solid var(--bd);border-radius:14px;padding:4px 16px;max-height:210px;overflow:auto;font:13px var(--mono)}
.ev{display:flex;gap:14px;padding:9px 0;border-bottom:1px solid var(--bd)}.ev:last-child{border:0}.ev .t{color:var(--mut)}
.empty{color:var(--mut);padding:10px 0}
footer{display:flex;justify-content:space-between;gap:16px;flex-wrap:wrap;color:var(--mut);font-size:12px;border-top:1px solid var(--bd);padding-top:18px}
footer input{font:12px var(--mono);padding:7px 10px;border:1px solid var(--bd);border-radius:8px;width:230px;background:var(--card)}
footer button{font:600 12px var(--sans);padding:7px 14px;border:0;border-radius:8px;background:var(--ink);color:#fff;cursor:pointer}
@media(max-width:760px){.hero,.signals{grid-template-columns:1fr}.msg{font-size:20px}}
</style></head><body><div class="wrap">
<nav><div class="logo"><span class="dot" id="dot"></span>sonicguard</div><div class="badge" id="badge">connecting...</div></nav>
<div class="hero"><div><h1 id="st">STARTING</h1><div class="sub" id="cause">Listening to the machine</div></div>
<div id="rows"></div></div>
<div class="signals">
<div class="card"><div class="lab">Machine health</div><div class="hb">
<svg class="ring" viewBox="0 0 64 64"><circle class="t" cx="32" cy="32" r="27"/><circle class="v" id="ring" cx="32" cy="32" r="27" stroke-dasharray="0 170"/></svg>
<div><div class="num" id="hnum">--</div><div class="tag" id="htag">waiting</div></div></div></div>
<div class="card"><div class="lab">What the model hears</div><div class="big" id="hear">Waiting for data...<span class="g">The first reading arrives within a couple of seconds.</span></div></div>
<div class="card"><div class="lab">This session</div>
<div class="sr"><span>Uptime</span><span id="s1">00:00:00</span></div>
<div class="sr"><span>Windows analysed</span><span id="s2">0</span></div>
<div class="sr"><span>CRITICAL alerts</span><span id="s3">0</span></div>
<div class="sr"><span>Windows in CRITICAL</span><span id="s4">0</span></div></div></div>
<div class="msg" id="msg">Listening...</div>
<div class="panel"><h2>Health trend (last 60 readings)</h2><svg id="chart" viewBox="0 0 1000 140" preserveAspectRatio="none"><polyline id="line" fill="none" stroke="#141412" stroke-width="2.5" stroke-linejoin="round" points=""/></svg></div>
<div class="panel"><h2>Event log</h2><div id="log"><div class="empty">No events yet. This fills in when the status changes.</div></div></div>
<footer><div><input id="url" placeholder="http://192.168.4.1"><button id="go">Connect</button>
<div style="margin-top:6px;max-width:520px">Opened from the device itself, this page connects automatically. Opened from a file, enter the device address. With no device it shows a clearly labelled demo.</div></div>
<div>Runs offline on the ESP32 &middot; no cloud</div></footer></div>
<script>
const $=i=>document.getElementById(i),HARM=['normal','silence','noise'],NAMES=['NORMAL','WARNING','CRITICAL'];
const COL=['#141412','#C98A1B','#C6402F'];
const CAUSE={normal:'Fan running OK',silence:'Quiet / fan off',noise:'Background noise ignored',loose_blade:'Loose blade (rotor imbalance)',blocked:'Blocked airflow'};
const esc=s=>String(s).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const cause=l=>CAUSE[l]||l,hms=s=>[s/3600|0,s/60%60|0,s%60].map(v=>String(v).padStart(2,'0')).join(':');
let base='',manual=false,sim=0,hist=[],last=-1,alerts=0,critW=0,built='';
function build(labels){const k=labels.join();if(k===built)return;built=k;
 $('rows').innerHTML=labels.map((l,i)=>'<div class="srow"><div class="stop"><span>'+esc(l)+'</span><span class="sval" id="v'+i+'">0%</span></div><div class="gauge"><div class="fill" id="f'+i+'"></div>'+(HARM.includes(l)?'':'<div class="tick"></div>')+'</div></div>').join('')+'<div class="hint">Tick = 80% confidence needed for a fault to count.</div>';}
function render(d){
 if(!d.windows||!d.labels.length)return;
 build(d.labels);const P=d.probs,L=d.labels,st=d.status;
 let top=0,fault=-1;P.forEach((p,i)=>{if(p>P[top])top=i;if(!HARM.includes(L[i])&&(fault<0||p>P[fault]))fault=i;});
 L.forEach((l,i)=>{$('v'+i).textContent=Math.round(P[i]*100)+'%';const f=$('f'+i);f.style.width=P[i]*100+'%';f.className='fill'+(!HARM.includes(l)&&P[i]>=.8?' risk':'');});
 const h=Math.round(100*P.reduce((a,p,i)=>a+(HARM.includes(L[i])?p:0),0));
 const c=st==2&&fault>=0?cause(L[fault]):st==1?'Unsure sound':cause(L[top]);
 const conf=Math.round(100*(st==2&&fault>=0?P[fault]:P[top]));
 const h1=$('st');h1.textContent=NAMES[st];h1.style.color=COL[st];$('cause').textContent=c;
 $('ring').setAttribute('stroke-dasharray',(169.6*h/100)+' 170');$('ring').style.stroke=COL[st];
 $('hnum').textContent=h;$('htag').textContent=h>=80?'Healthy':h>=50?'Check soon':'Fault likely';
 $('hear').innerHTML=esc(c)+'<span class="g">Top class '+esc(L[top])+' at '+Math.round(P[top]*100)+'% confidence.</span>';
 $('s1').textContent=hms(d.up);$('s2').textContent=d.windows;
 if(st==2)critW++;if(st==2&&last!=2)alerts++;$('s3').textContent=alerts;$('s4').textContent=critW;
 const g=['Machine sounds healthy. <span class="g">The model hears '+esc(c.toLowerCase())+' ('+conf+'% confidence). Nothing needs attention.</span>',
  'Something sounds unusual. <span class="g">The model is not sure what it hears, so keep an eye on the machine.</span>',
  'Fault detected: '+esc(c)+'. <span class="g">Confidence '+conf+'%. Inspect the machine soon.</span>'];
 $('msg').innerHTML=g[st];
 hist.push(h);if(hist.length>60)hist.shift();
 $('line').setAttribute('points',hist.map((v,i)=>(i*1000/59).toFixed(1)+','+(130-v*1.2).toFixed(1)).join(' '));
 if(st!==last){const lg=$('log');if(last===-1)lg.innerHTML='';
  const e=document.createElement('div');e.className='ev';
  e.innerHTML='<span class="t">'+new Date().toLocaleTimeString()+'</span><span style="color:'+COL[st]+';font-weight:700">'+NAMES[st]+'</span><span>'+esc(c)+'</span>';
  lg.insertBefore(e,lg.firstChild);while(lg.children.length>30)lg.removeChild(lg.lastChild);last=st;}
}
function conn(live){$('dot').className='dot'+(live?' on':'');const b=$('badge');b.className='badge'+(live?'':' demo');
 b.textContent=live?'Live from device':'DEMO - simulated data, not from hardware';}
function simTick(){sim++;const ph=Math.floor(sim/10)%4,L=['normal','silence','noise','loose_blade','blocked'];
 const T=[[.94,.02,.02,.01,.01],[.04,.03,.90,.02,.01],[.02,.01,.03,.91,.03],[.02,.01,.03,.04,.90]][ph];
 render({status:ph>1?2:0,labels:L,probs:T.map(p=>Math.max(0,p+(Math.random()-.5)*.04)),windows:sim,up:sim,peak:0});}
function poll(){fetch(base+'/data',{cache:'no-store'}).then(r=>r.json()).then(d=>{conn(true);render(d);}).catch(()=>{conn(false);simTick();});}
$('go').onclick=()=>{base=$('url').value.replace(/\/$/,'');last=-1;hist=[];};
if(location.protocol==='file:'){base='';}
setInterval(poll,1000);poll();
</script></body></html>
)DASH";

static WebServer dashServer(80);
static portMUX_TYPE dashMux = portMUX_INITIALIZER_UNLOCKED;
static char dashBuf[640] = "{\"status\":0,\"labels\":[],\"probs\":[],\"peak\":0,\"windows\":0,\"up\":0}";
static uint32_t dashWindows = 0;

static void dashHandleData() {
  char local[640];
  portENTER_CRITICAL(&dashMux);
  memcpy(local, dashBuf, sizeof(local));
  portEXIT_CRITICAL(&dashMux);
  dashServer.sendHeader("Access-Control-Allow-Origin", "*");
  dashServer.sendHeader("Cache-Control", "no-store");
  dashServer.send(200, "application/json", local);
}

static void dashTask(void *) {
  for (;;) {
    dashServer.handleClient();
    vTaskDelay(pdMS_TO_TICKS(3));
  }
}

static void dashboardBegin() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(DASH_SSID, DASH_PASS);
  dashServer.on("/", []() { dashServer.send_P(200, "text/html", DASH_HTML); });
  dashServer.on("/data", dashHandleData);
  dashServer.begin();
  xTaskCreatePinnedToCore(dashTask, "dash", 6144, NULL, 1, NULL, 0);
  Serial.print("Dashboard: http://");
  Serial.println(WiFi.softAPIP());
}

// status: 0 NORMAL, 1 WARNING, 2 CRITICAL
static void dashboardUpdate(int status, const ei_impulse_result_t &r, int peak) {
  char buf[640];
  int n = snprintf(buf, sizeof(buf), "{\"status\":%d,\"peak\":%d,\"windows\":%u,\"up\":%u,\"labels\":[",
                   status, peak, (unsigned)(++dashWindows), (unsigned)(millis() / 1000));
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT && n < (int)sizeof(buf); i++)
    n += snprintf(buf + n, sizeof(buf) - n, "%s\"%s\"", i ? "," : "", r.classification[i].label);
  if (n < (int)sizeof(buf)) n += snprintf(buf + n, sizeof(buf) - n, "],\"probs\":[");
  for (size_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT && n < (int)sizeof(buf); i++)
    n += snprintf(buf + n, sizeof(buf) - n, "%s%.3f", i ? "," : "", r.classification[i].value);
  if (n < (int)sizeof(buf)) n += snprintf(buf + n, sizeof(buf) - n, "]}");
  if (n >= (int)sizeof(buf)) return;
  portENTER_CRITICAL(&dashMux);
  memcpy(dashBuf, buf, n + 1);
  portEXIT_CRITICAL(&dashMux);
}
