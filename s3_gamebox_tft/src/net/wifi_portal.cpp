#include "wifi_portal.h"
#include "net_client.h"
#include <WiFi.h>
#include <WebServer.h>
#include <stdio.h>
#include <string.h>

namespace portal {

const char* const AP_SSID = "GameBoxS3";
const char* const AP_PASS = "12345678";

static WebServer* g_srv        = nullptr;
static Storage*   g_store      = nullptr;
static Input*     g_input      = nullptr;
static uint8_t    g_gameCount  = 53;
static bool       g_apRunning  = false;
static char       g_ipBuf[20]  = "192.168.4.1";
static char       g_lastEvt[40]= "Waiting for phone...";

static void setEvt(const char* s) {
  strncpy(g_lastEvt, s, sizeof(g_lastEvt) - 1);
  g_lastEvt[sizeof(g_lastEvt) - 1] = 0;
}

static const char HTML_INDEX[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Game Box S3 Studio</title>
<style>
  :root{--bg:#08080a;--card:#141824;--bdr:#263048;--cy:#00d4ff;--tx:#f4f7ff;--mu:#8a96b2;--gd:#ffce40;--rd:#ff4868;}
  *{box-sizing:border-box;font-family:system-ui,-apple-system,sans-serif;}
  body{margin:0;padding:14px;background:var(--bg);color:var(--tx);}
  .hdr{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;border-bottom:1px solid var(--bdr);padding-bottom:10px;}
  .hdr h1{font-size:18px;margin:0;color:var(--cy);letter-spacing:.5px;}
  .pill{font-size:11px;padding:3px 8px;border-radius:99px;background:#0e2c3a;color:var(--cy);border:1px solid #0088aa;}
  .card{background:var(--card);border:1px solid var(--bdr);border-radius:12px;padding:14px;margin-bottom:12px;}
  .card h2{font-size:13px;margin:0 0 10px 0;color:var(--cy);text-transform:uppercase;letter-spacing:.8px;}
  .row{display:flex;gap:8px;flex-wrap:wrap;}
  .stat{flex:1;min-width:90px;background:#0d1018;border:1px solid var(--bdr);border-radius:8px;padding:8px;text-align:center;}
  .stat .v{font-size:18px;font-weight:700;color:var(--gd);}
  .stat .l{font-size:11px;color:var(--mu);}
  input,textarea{width:100%;background:#0a0d14;color:var(--tx);border:1px solid var(--bdr);border-radius:8px;padding:10px;margin:6px 0 10px 0;font-size:14px;}
  .btn{display:inline-block;width:100%;padding:11px;border:none;border-radius:8px;font-weight:700;font-size:14px;cursor:pointer;text-align:center;text-decoration:none;margin-top:4px;}
  .btn-cy{background:var(--cy);color:#040810;}
  .btn-dk{background:#1d2436;color:var(--tx);border:1px solid var(--bdr);}
  .btn-rd{background:#3a1420;color:#ff90a4;border:1px solid #782038;}
  .msg{font-size:12px;color:var(--cy);margin-top:6px;min-height:16px;}
</style>
</head>
<body>
  <div class="hdr">
    <h1>GAME BOX S3</h1>
    <span class="pill">v11.5 STUDIO</span>
  </div>

  <div class="card">
    <h2>Console Telemetry</h2>
    <div class="row">
      <div class="stat"><div class="v" id="sCoins">--</div><div class="l">COINS</div></div>
      <div class="stat"><div class="v" id="sPlays">--</div><div class="l">PLAYS</div></div>
      <div class="stat"><div class="v" id="sTroph">--/16</div><div class="l">TROPHIES</div></div>
    </div>
    <div class="row" style="margin-top:10px;">
      <a class="btn btn-cy" href="/p2" style="flex:1">2P Controller Pad</a>
      <button class="btn btn-rd" onclick="stopAp()" style="flex:1">Stop AP / Reclaim RAM</button>
    </div>
    <div class="msg" id="stMsg"></div>
  </div>

  <div class="card">
    <h2>1-Tap Phone Clock Sync</h2>
    <button class="btn btn-cy" onclick="syncClock()">Sync Console Clock + Timezone</button>
    <div class="msg" id="clkMsg"></div>
  </div>

  <div class="card">
    <h2>Home Wi-Fi (Online Wordle &amp; NTP)</h2>
    <form onsubmit="saveWifi(event)">
      <input id="ssid" maxlength="32" placeholder="Home Wi-Fi SSID" required>
      <input id="pass" type="password" maxlength="64" placeholder="Wi-Fi Password">
      <button class="btn btn-cy" type="submit">Save Wi-Fi to NVS</button>
    </form>
    <div class="msg" id="wfMsg"></div>
  </div>

  <div class="card">
    <h2>Save Backup &amp; Restore</h2>
    <div class="row">
      <a class="btn btn-dk" href="/export" download="gamebox_s3_save.json" style="flex:1">Download JSON</a>
      <button class="btn btn-dk" onclick="restoreJson()" style="flex:1">Import JSON Below</button>
    </div>
    <textarea id="imp" rows="3" placeholder="Paste exported JSON save backup here..."></textarea>
    <div class="msg" id="bakMsg"></div>
  </div>

<script>
async function loadStatus(){
  try{
    let r = await fetch('/status');
    let j = await r.json();
    document.getElementById('sCoins').textContent = '$' + j.coins;
    document.getElementById('sPlays').textContent = j.played;
    document.getElementById('sTroph').textContent = j.trophies + '/16';
    if(j.ssid) document.getElementById('ssid').placeholder = 'Saved: ' + j.ssid;
  }catch(e){}
}
async function syncClock(){
  let ep = Math.floor(Date.now()/1000);
  let tz = -new Date().getTimezoneOffset();
  let r = await fetch('/sync?ep=' + ep + '&tz=' + tz);
  document.getElementById('clkMsg').textContent = await r.text();
}
async function saveWifi(ev){
  ev.preventDefault();
  let b = 'ssid=' + encodeURIComponent(document.getElementById('ssid').value) +
          '&pass=' + encodeURIComponent(document.getElementById('pass').value);
  let r = await fetch('/wifi', {method:'POST', headers:{'Content-Type':'application/x-www-form-urlencoded'}, body:b});
  document.getElementById('wfMsg').textContent = await r.text();
  loadStatus();
}
async function restoreJson(){
  let raw = document.getElementById('imp').value.trim();
  if(!raw){ document.getElementById('bakMsg').textContent='Paste JSON first.'; return; }
  let r = await fetch('/import', {method:'POST', body:raw});
  document.getElementById('bakMsg').textContent = await r.text();
  loadStatus();
}
async function stopAp(){
  await fetch('/p2stop', {method:'POST'});
  document.getElementById('stMsg').textContent = 'AP Shutting Down...';
}
loadStatus();
</script>
</body>
</html>)HTML";

static const char HTML_P2[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>Game Box S3 - 2P Pad</title>
<style>
  *{box-sizing:border-box;touch-action:none;user-select:none;-webkit-user-select:none;}
  html,body{margin:0;padding:0;height:100%;background:#08080a;color:#f4f7ff;font-family:system-ui,sans-serif;overflow:hidden;}
  .top{display:flex;justify-content:space-between;align-items:center;padding:8px 14px;background:#141824;border-bottom:1px solid #263048;}
  .top span{color:#00d4ff;font-weight:700;font-size:14px;}
  .top a,.top button{background:#1f273b;color:#fff;border:1px solid #324060;border-radius:6px;padding:6px 10px;text-decoration:none;font-size:12px;}
  .pad{display:flex;height:calc(100% - 48px);align-items:center;justify-content:space-around;padding:10px;}
  .dpad{display:grid;grid-template-columns:64px 64px 64px;grid-template-rows:64px 64px 64px;gap:6px;}
  .btn{background:#141824;border:2px solid #2b3854;border-radius:14px;display:flex;align-items:center;justify-content:center;font-weight:800;font-size:20px;color:#dbe6ff;}
  .btn.on{background:#00d4ff;color:#050910;border-color:#fff;}
  .acts{display:flex;gap:18px;align-items:center;}
  .ab{width:86px;height:86px;border-radius:50%;font-size:26px;}
  .ab.a{border-color:#00d4ff;color:#00d4ff;}
  .ab.b{border-color:#ff4868;color:#ff4868;margin-top:-36px;}
  .ab.on{background:#00d4ff;color:#050910;border-color:#fff;}
  @media (max-width:520px){
    .pad{padding:6px;justify-content:space-between;}
    .dpad{grid-template-columns:48px 48px 48px;grid-template-rows:48px 48px 48px;gap:4px;}
    .acts{gap:10px;}
    .ab{width:68px;height:68px;font-size:20px;}
    .ab.b{margin-top:-24px;}
  }
</style>
</head>
<body>
  <div class="top">
    <span>2P WIRELESS PAD</span>
    <div>
      <a href="/">Portal</a>
      <button onclick="fetch('/p2stop',{method:'POST'})">Stop AP</button>
    </div>
  </div>
  <div class="pad">
    <div class="dpad">
      <div></div><div class="btn" id="u">^</div><div></div>
      <div class="btn" id="l">&lt;</div><div></div><div class="btn" id="r">&gt;</div>
      <div></div><div class="btn" id="d">v</div><div></div>
    </div>
    <div class="acts">
      <div class="btn ab b" id="bb">B</div>
      <div class="btn ab a" id="ba">A</div>
    </div>
  </div>
<script>
const st={u:0,d:0,l:0,r:0,ba:0,bb:0};
let dirty=false, inflight=false;
function bind(id){
  const el=document.getElementById(id);
  const set=(v,ev)=>{
    if(ev) ev.preventDefault();
    if(st[id]!==v){ st[id]=v; el.classList.toggle('on', !!v); dirty=true; send(); }
  };
  el.addEventListener('touchstart',e=>set(1,e),{passive:false});
  el.addEventListener('touchend',e=>set(0,e),{passive:false});
  el.addEventListener('touchcancel',e=>set(0,e),{passive:false});
  el.addEventListener('mousedown',e=>set(1,e));
  el.addEventListener('mouseup',e=>set(0,e));
  el.addEventListener('mouseleave',e=>set(0,e));
}
['u','d','l','r','ba','bb'].forEach(bind);
async function send(){
  if(inflight) return;
  inflight=true; dirty=false;
  const x=(st.r?1:0)-(st.l?1:0), y=(st.d?1:0)-(st.u?1:0);
  try{ await fetch('/p2cmd?x='+x+'&y='+y+'&a='+st.ba+'&b='+st.bb, {keepalive:true}); }catch(e){}
  inflight=false;
  if(dirty) requestAnimationFrame(send);
}
setInterval(()=>send(), 140);
</script>
</body>
</html>)HTML";

static int popcount32(uint32_t v) {
  int c = 0;
  while (v) { c += (int)(v & 1U); v >>= 1; }
  return c;
}

void startPortal(Storage& store, Input& input, uint8_t gameCount) {
  g_store = &store;
  g_input = &input;
  g_gameCount = gameCount;
  if (g_apRunning && g_srv) return;

#ifndef HOST_TFT_EMU
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  delay(80);
  IPAddress ip = WiFi.softAPIP();
  snprintf(g_ipBuf, sizeof(g_ipBuf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
#else
  snprintf(g_ipBuf, sizeof(g_ipBuf), "192.168.4.1");
#endif

  if (!g_srv) g_srv = new WebServer(80);

  g_srv->on("/", HTTP_GET, []() {
    g_srv->send_P(200, "text/html", HTML_INDEX);
  });

  g_srv->on("/p2", HTTP_GET, []() {
    setEvt("2P Phone Pad Connected");
    g_srv->send_P(200, "text/html", HTML_P2);
  });

  g_srv->on("/status", HTTP_GET, []() {
    if (!g_store) { g_srv->send(500, "application/json", "{}"); return; }
    char buf[192];
    snprintf(buf, sizeof(buf),
             "{\"coins\":%lu,\"played\":%lu,\"trophies\":%d,\"ssid\":\"%s\"}",
             (unsigned long)g_store->stats.coins,
             (unsigned long)g_store->stats.totalPlayed,
             popcount32(g_store->stats.trophiesMask),
             g_store->cfg.wifiSsid);
    g_srv->send(200, "application/json", buf);
  });

  g_srv->on("/sync", HTTP_GET, []() {
    if (!g_srv->hasArg("ep") || !g_store) {
      g_srv->send(400, "text/plain", "Missing epoch");
      return;
    }
    uint32_t ep = (uint32_t)strtoul(g_srv->arg("ep").c_str(), nullptr, 10);
    int16_t tz = g_srv->hasArg("tz") ? (int16_t)g_srv->arg("tz").toInt() : g_store->cfg.tzOffsetMin;
    g_store->cfg.tzOffsetMin = tz;
    g_store->saveSettings();
    net::applyClockEpoch(ep, tz);
    setEvt("Phone Clock Synced!");
    g_srv->send(200, "text/plain", "Clock synced OK!");
  });

  g_srv->on("/wifi", HTTP_POST, []() {
    if (!g_store || !g_srv->hasArg("ssid")) {
      g_srv->send(400, "text/plain", "Missing SSID");
      return;
    }
    String s = g_srv->arg("ssid");
    String p = g_srv->hasArg("pass") ? g_srv->arg("pass") : "";
    s.trim();
    strncpy(g_store->cfg.wifiSsid, s.c_str(), sizeof(g_store->cfg.wifiSsid) - 1);
    g_store->cfg.wifiSsid[sizeof(g_store->cfg.wifiSsid) - 1] = 0;
    strncpy(g_store->cfg.wifiPass, p.c_str(), sizeof(g_store->cfg.wifiPass) - 1);
    g_store->cfg.wifiPass[sizeof(g_store->cfg.wifiPass) - 1] = 0;
    g_store->saveSettings();
    g_store->awardTrophy(15); // Trophy WIFI_SYNC
    setEvt("Home Wi-Fi Saved");
    g_srv->send(200, "text/plain", "Saved to NVS! Wordle & NTP ready.");
  });

  g_srv->on("/export", HTTP_GET, []() {
    if (!g_store) { g_srv->send(500, "text/plain", "{}"); return; }
    String out;
    g_store->exportJson(out, g_gameCount);
    setEvt("Backup Exported");
    g_srv->send(200, "application/json", out);
  });

  g_srv->on("/import", HTTP_POST, []() {
    if (!g_store || !g_srv->hasArg("plain")) {
      g_srv->send(400, "text/plain", "Empty payload");
      return;
    }
    bool ok = g_store->importJson(g_srv->arg("plain"), g_gameCount);
    setEvt(ok ? "Backup Restored!" : "Invalid Backup JSON");
    g_srv->send(ok ? 200 : 400, "text/plain", ok ? "Restore Complete!" : "Invalid JSON");
  });

  g_srv->on("/p2cmd", HTTP_GET, []() {
    if (g_input) {
      int dx = g_srv->arg("x").toInt();
      int dy = g_srv->arg("y").toInt();
      bool a = g_srv->arg("a").toInt() != 0;
      bool b = g_srv->arg("b").toInt() != 0;
      g_input->updateP2((int8_t)dx, (int8_t)dy, a, b, millis());
    }
    g_srv->send(200, "text/plain", "ok");
  });

  g_srv->on("/p2stop", HTTP_POST, []() {
    g_srv->send(200, "text/plain", "Stopping AP");
    setEvt("AP Stopped");
    stopPortal();
  });

  g_srv->enableDelay(false); // TCP_NODELAY for ultra-low-latency 2P packets
  g_srv->begin();
  g_apRunning = true;
  setEvt("AP Online");
}

void stopPortal() {
  if (g_srv) {
    g_srv->stop();
    delete g_srv;
    g_srv = nullptr;
  }
  g_apRunning = false;
  if (g_input) {
    g_input->p2 = P2ControllerState{};
  }
#ifndef HOST_TFT_EMU
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
#endif
  setEvt("AP Stopped");
}

void pollPortal() {
  if (g_apRunning && g_srv) {
    g_srv->handleClient();
  }
}

bool isApActive() {
  return g_apRunning;
}

uint8_t clientCount() {
#ifndef HOST_TFT_EMU
  return g_apRunning ? (uint8_t)WiFi.softAPgetStationNum() : 0;
#else
  return 0;
#endif
}

const char* ipString() {
  return g_ipBuf;
}

const char* lastEvent() {
  return g_lastEvt;
}

} // namespace portal
