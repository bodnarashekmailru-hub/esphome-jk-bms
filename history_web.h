#pragma once
#include "esphome.h"
#include "esphome/components/web_server_base/web_server_base.h"

struct __attribute__((packed)) HistPoint {
  uint8_t hour;
  uint8_t min;
  uint8_t evse_a;
  uint16_t grid_v;
  int16_t bat_a;
  uint8_t soc;
  uint8_t relays;
};

static HistPoint* hist_buf = nullptr;
static int hist_cap = 1440;

class HistoryWebHandler : public AsyncWebHandler {
 public:
  bool canHandle(AsyncWebServerRequest *request) const override {
    char buf[esphome::URL_BUF_SIZE];
    auto u = request->url_to(buf);
    return u == "/history" || u == "/history.json";
  }

  void handleRequest(AsyncWebServerRequest *request) override {
    char buf[esphome::URL_BUF_SIZE];
    if (request->url_to(buf) == "/history.json") {
      AsyncResponseStream *response = request->beginResponseStream("application/json");
      response->print("[");
      if (hist_buf != nullptr && hist_cap > 0) {
        int cnt = id(hist_count);
        int start = (cnt < hist_cap) ? 0 : id(hist_idx);
        for (int i = 0; i < cnt; i++) {
          int idx = (start + i) % hist_cap;
          HistPoint &p = hist_buf[idx];
          if (i > 0) response->print(",");
          response->printf("{\"t\":\"%02d:%02d\",\"ea\":%d,\"gv\":%d,\"ba\":%.1f,\"soc\":%d,\"r\":%d}",
                           p.hour, p.min, p.evse_a, p.grid_v, p.bat_a / 10.0f, p.soc, p.relays);
        }
      }
      response->print("]");
      request->send(response);
      return;
    }

    AsyncResponseStream *res = request->beginResponseStream("text/html; charset=utf-8");
    res->print(R"rawliteral(
<!DOCTYPE html><html lang="uk"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ESP32-S3 Енергомонітор 24 год</title>
<style>
body{background:#0f172a;color:#e2e8f0;font-family:system-ui,-apple-system,sans-serif;margin:0;padding:12px}
.hdr{display:flex;justify-content:space-between;align-items:center;background:#1e293b;padding:12px 16px;border-radius:10px;margin-bottom:12px;border:1px solid #334155}
.btn{background:#3b82f6;color:#fff;text-decoration:none;padding:8px 14px;border-radius:6px;font-weight:600;font-size:14px}
.card{background:#1e293b;border:1px solid #334155;border-radius:10px;padding:12px;margin-bottom:12px}
h3{margin:0 0 8px 0;font-size:15px;color:#94a3b8}
canvas{width:100%;height:190px;display:block}
.leg{display:flex;gap:14px;font-size:12px;margin-top:6px;flex-wrap:wrap}
.dot{width:10px;height:10px;border-radius:50%;display:inline-block;margin-right:4px}
#tip{position:fixed;background:#020617;border:1px solid #475569;padding:8px 10px;border-radius:6px;font-size:12px;pointer-events:none;display:none;z-index:99}
</style></head><body>
<div class="hdr"><div><b>ESP32-S3 Добовий монітор (24 год)</b></div><a class="btn" href="/">← Налаштування</a></div>
<div class="card"><h3>1. Зарядка Авто (А) та Напруга мережі (В)</h3><canvas id="c1"></canvas>
<div class="leg"><span><i class="dot" style="background:#38bdf8"></i>Струм авто (А)</span><span><i class="dot" style="background:#facc15"></i>Напруга мережі (В)</span></div></div>
<div class="card"><h3>2. Акумулятор JK-BMS: Струм (А) та Заряд (%)</h3><canvas id="c2"></canvas>
<div class="leg"><span><i class="dot" style="background:#4ade80"></i>Струм АКБ (+заряд / -розряд)</span><span><i class="dot" style="background:#c084fc"></i>Заряд АКБ (%)</span></div></div>
<div class="card"><h3>3. Робота навантажень (Бойлер та ТЕНи 1-3)</h3><canvas id="c3" style="height:120px"></canvas>
<div class="leg"><span><i class="dot" style="background:#f97316"></i>Бойлер</span><span><i class="dot" style="background:#ef4444"></i>ТЕН 1</span><span><i class="dot" style="background:#eab308"></i>ТЕН 2</span><span><i class="dot" style="background:#22c55e"></i>ТЕН 3</span></div></div>
<div id="tip"></div>
<script>
let D=[];
async function load(){
  const r=await fetch('/history.json'); D=await r.json();
  draw();
}
function setup(id){
  const c=document.getElementById(id),dpr=window.devicePixelRatio||1,rc=c.getBoundingClientRect();
  c.width=rc.width*dpr; c.height=rc.height*dpr;
  const ctx=c.getContext('2d'); ctx.scale(dpr,dpr);
  return {ctx,w:rc.width,h:rc.height};
}
function draw(){
  if(!D.length) return;
  const n=D.length, pL=36, pR=36, pT=10, pB=20;
  let {ctx,w,h}=setup('c1'), gw=w-pL-pR, gh=h-pT-pB;
  ctx.strokeStyle='#334155'; ctx.lineWidth=1;
  for(let i=0;i<=4;i++){let y=pT+gh*i/4;ctx.beginPath();ctx.moveTo(pL,y);ctx.lineTo(w-pR,y);ctx.stroke();
    ctx.fillStyle='#94a3b8';ctx.font='10px sans-serif';ctx.fillText(Math.round(32*(4-i)/4)+'A',2,y+3);
    ctx.fillText(Math.round(170+80*(4-i)/4)+'V',w-pR+4,y+3);
  }
  ctx.strokeStyle='#38bdf8'; ctx.lineWidth=2; ctx.beginPath();
  D.forEach((d,i)=>{let x=pL+gw*i/Math.max(1,n-1),y=pT+gh*(1-d.ea/32); i?ctx.lineTo(x,y):ctx.moveTo(x,y);}); ctx.stroke();
  ctx.strokeStyle='#facc15'; ctx.setLineDash([4,3]); ctx.beginPath();
  D.forEach((d,i)=>{if(d.gv<100)return; let x=pL+gw*i/Math.max(1,n-1),y=pT+gh*(1-Math.min(80,Math.max(0,d.gv-170))/80); i?ctx.lineTo(x,y):ctx.moveTo(x,y);}); ctx.stroke(); ctx.setLineDash([]);
  ({ctx,w,h}=setup('c2')); gw=w-pL-pR; gh=h-pT-pB;
  let y0=pT+gh*0.6; ctx.strokeStyle='#475569'; ctx.beginPath(); ctx.moveTo(pL,y0); ctx.lineTo(w-pR,y0); ctx.stroke();
  ctx.fillStyle='#94a3b8'; ctx.font='10px sans-serif'; ctx.fillText('+60A',2,pT+8); ctx.fillText('0A',8,y0+3); ctx.fillText('-40A',2,pT+gh);
  ctx.fillText('100%',w-pR+4,pT+8); ctx.fillText('0%',w-pR+4,pT+gh);
  ctx.strokeStyle='#4ade80'; ctx.lineWidth=2; ctx.beginPath();
  D.forEach((d,i)=>{let x=pL+gw*i/Math.max(1,n-1),y=d.ba>=0?y0-(gh*0.6)*Math.min(60,d.ba)/60:y0+(gh*0.4)*Math.min(40,-d.ba)/40; i?ctx.lineTo(x,y):ctx.moveTo(x,y);}); ctx.stroke();
  ctx.strokeStyle='#c084fc'; ctx.beginPath();
  D.forEach((d,i)=>{let x=pL+gw*i/Math.max(1,n-1),y=pT+gh*(1-d.soc/100); i?ctx.lineTo(x,y):ctx.moveTo(x,y);}); ctx.stroke();
  ({ctx,w,h}=setup('c3')); gw=w-pL-pR; gh=h-pT-pB;
  const cols=['#f97316','#ef4444','#eab308','#22c55e'], lbls=['Бойл','ТЕН1','ТЕН2','ТЕН3'];
  for(let b=0;b<4;b++){
    let y=pT+b*(gh/4)+2, bh=(gh/4)-4;
    ctx.fillStyle='#94a3b8'; ctx.font='10px sans-serif'; ctx.fillText(lbls[b],2,y+bh-2);
    D.forEach((d,i)=>{
      if(d.r & (1<<b)){
        let x=pL+gw*i/Math.max(1,n), bw=Math.max(2,gw/Math.max(1,n)+1);
        ctx.fillStyle=cols[b]; ctx.fillRect(x,y,bw,bh);
      }
    });
  }
  ctx.fillStyle='#94a3b8'; ctx.font='10px sans-serif';
  [0, Math.floor(n/2), n-1].forEach(idx=>{if(D[idx]){let x=pL+gw*idx/Math.max(1,n-1); ctx.fillText(D[idx].t,x-14,h-4);}});
}
['c1','c2','c3'].forEach(id=>{
  document.getElementById(id).onmousemove=e=>{
    if(!D.length)return;
    const rc=e.target.getBoundingClientRect(), x=e.clientX-rc.left-36, gw=rc.width-72;
    const idx=Math.max(0,Math.min(D.length-1,Math.round((x/gw)*(D.length-1)))), d=D[idx];
    const tip=document.getElementById('tip'); tip.style.display='block';
    tip.style.left=Math.min(window.innerWidth-170,e.clientX+10)+'px'; tip.style.top=(e.clientY-65)+'px';
    tip.innerHTML=`<b>${d.t}</b><br>Авто: ${d.ea} А | Мережа: ${d.gv} В<br>АКБ: ${d.ba} А (${d.soc}%)<br>Реле: ${(d.r&1)?'Бойл ':''}${(d.r&2)?'Т1 ':''}${(d.r&4)?'Т2 ':''}${(d.r&8)?'Т3':''}`;
  };
  document.getElementById(id).onmouseleave=()=>document.getElementById('tip').style.display='none';
});
window.onresize=draw; load(); setInterval(load,60000);
</script></body></html>
)rawliteral");
    request->send(res);
  }
};
