#pragma once
// Weboberfläche – wird direkt aus dem Flash der Zentrale ausgeliefert.
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#e9eaec">
<title>Gartenbahn</title>
<script>try{var t=localStorage.getItem('gbTheme');if(t==='light'||t==='dark')document.documentElement.dataset.theme=t;if(localStorage.getItem('gbExpert')==='1')document.documentElement.classList.add('expert');}catch(e){}</script>
<style>
/* Farben: Akzent LGB-Rot, Grautöne hell/dunkel. --ok = "in Ordnung" (grün), --ring = Not-Aus-Gelb */
:root{color-scheme:light;--bg:#e9eaec;--card:#fff;--ink:#1f2124;--mute:#686c73;--line:#d4d6da;--seg:#e2e4e7;
  --acc:#c3121c;--acc-ink:#fff;--ok:#2e7d32;--ok-ink:#fff;--ok-bg:rgba(46,125,50,.13);--warn:#c98a14;--stop:#e30613;--ring:#ffcc00}
@media (prefers-color-scheme:dark){:root:not([data-theme=light]){color-scheme:dark;--bg:#1b1c1f;--card:#25272b;--ink:#eceef1;--mute:#9a9ea6;--line:#383b40;--seg:#2f3236;
  --acc:#d42a33;--acc-ink:#fff;--ok:#43a047;--ok-ink:#fff;--ok-bg:rgba(67,160,71,.18);--warn:#e0a83e;--stop:#ff3b30;--ring:#ffcc00}}
:root[data-theme=dark]{color-scheme:dark;--bg:#1b1c1f;--card:#25272b;--ink:#eceef1;--mute:#9a9ea6;--line:#383b40;--seg:#2f3236;
  --acc:#d42a33;--acc-ink:#fff;--ok:#43a047;--ok-ink:#fff;--ok-bg:rgba(67,160,71,.18);--warn:#e0a83e;--stop:#ff3b30;--ring:#ffcc00}
*{box-sizing:border-box}
[hidden]{display:none!important}
/* Expertenmodus: .xp nur für Experten, .nxp nur im Standardmodus */
html:not(.expert) .xp,html.expert .nxp{display:none!important}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.4 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;-webkit-tap-highlight-color:transparent}
button{font:inherit;cursor:pointer}
button:disabled{opacity:.4;cursor:default}
header{position:sticky;top:0;z-index:5;background:var(--bg);display:flex;align-items:center;gap:12px;padding:10px 16px;border-bottom:1px solid var(--line)}
h1{font-size:20px;margin:0;flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.conn{font-size:13px;color:var(--mute);display:flex;align-items:center;gap:6px}
.dot{width:10px;height:10px;border-radius:50%;background:var(--stop);flex:none}
.dot.ok{background:var(--ok)}
.dot.warn{background:#e0a800}
#alarm{position:fixed;left:0;right:0;bottom:0;z-index:50;background:var(--stop);color:#fff;padding:12px 16px;display:flex;gap:12px;align-items:center;flex-wrap:wrap;font-weight:700;animation:blink 1s infinite}
#alarm span{flex:1;min-width:200px}
#alarm .btn{background:#fff;color:var(--stop);border:0;font-weight:800}
#estop{background:var(--stop);color:#fff;border:0;border-radius:12px;padding:12px 18px;font-weight:800;letter-spacing:.5px;box-shadow:0 0 0 3px var(--ring),0 3px 6px rgba(0,0,0,.25)}
#estop:active{transform:translateY(1px)}
#estop.on{animation:blink .5s infinite}
main{max-width:1100px;margin:0 auto;padding:16px}
.narrow{max-width:640px}
.sec{display:flex;align-items:center;justify-content:space-between;gap:8px;margin:8px 0 10px}
h2{font-size:13px;text-transform:uppercase;letter-spacing:1px;color:var(--mute);margin:0}
h3{font-size:17px;margin:0 0 6px}
.grid{display:grid;gap:12px;grid-template-columns:repeat(auto-fill,minmax(290px,1fr))}
.grid.sm{grid-template-columns:repeat(auto-fill,minmax(165px,1fr))}
.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:16px;transition:opacity .2s}
.card+.card{margin-top:12px}
.grid .card+.card{margin-top:0}
.card.off{opacity:.55}
.row{display:flex;align-items:center;gap:8px}
.wrap{flex-wrap:wrap}
.name{font-weight:700;font-size:18px;flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.pill{font-size:12px;padding:3px 9px;border-radius:99px;background:var(--seg);color:var(--mute);white-space:nowrap}
.pill.ok{background:var(--ok);color:var(--ok-ink)}
.pill.warn{background:var(--warn);color:#000}
.pill.upd{background:transparent;border:1px solid var(--warn);color:var(--warn)}
.ib{border:1px solid var(--line);background:var(--card);color:var(--mute);border-radius:50%;width:30px;height:30px;padding:0;font:600 15px/1 Georgia,serif;flex:none}
.mac{font:12px ui-monospace,Consolas,monospace;color:var(--mute)}
.mute{color:var(--mute);font-size:14px}
.speed{font-size:42px;font-weight:800;font-variant-numeric:tabular-nums;margin-top:6px;line-height:1.1}
.speed small{font-size:16px;color:var(--mute);font-weight:500}
.bar{height:6px;background:var(--seg);border-radius:3px;overflow:hidden;margin:6px 0 4px}
.bar i{display:block;height:100%;width:0;background:var(--acc);transition:width .3s}
.info{font-size:13px;color:var(--mute);min-height:18px}
input[type=range]{width:100%;height:44px;margin:4px 0;accent-color:var(--acc)}
.seg{display:flex;background:var(--seg);border-radius:12px;padding:4px;gap:4px}
.seg button{flex:1;border:0;background:transparent;color:var(--ink);padding:12px 4px;border-radius:9px;font-weight:600}
.seg button.on{background:var(--acc);color:var(--acc-ink)}
.seg button.stp.on{background:var(--ink);color:var(--card)}
.btn{border:1px solid var(--line);background:var(--card);color:var(--ink);border-radius:10px;padding:8px 12px;font-size:14px}
.btn.pri{background:var(--acc);border-color:var(--acc);color:var(--acc-ink);font-weight:600}
.btn.big{padding:12px 18px;font-size:16px}
.addmenu{display:flex;flex-direction:column;gap:10px}
.addmenu .btn{text-align:left;display:grid;grid-template-columns:auto 1fr;column-gap:12px;align-items:center}
.addmenu .btn small{grid-column:2;color:var(--mute);font-size:13px}
.btn.red{background:transparent;border-color:var(--stop);color:var(--stop);font-weight:700}
.btn.red.on{background:var(--stop);color:#fff;animation:blink .5s infinite}
.btn.nh{border-width:2px;box-shadow:0 0 0 2px var(--ring)}
.foot{display:flex;justify-content:space-between;gap:8px;margin-top:10px}
.light.on{background:#f6c343;border-color:#f6c343;color:#000}
.seg button.on{box-shadow:0 2px 6px rgba(0,0,0,.25)}
.light{min-width:120px}
.light b{font-weight:700}
.sw{padding:12px}
.sw .name{font-size:16px}
.sw .where{margin:2px 0 6px}
.sw.fail{border-color:var(--stop)}
.sw.new{box-shadow:0 0 0 3px var(--acc);transition:box-shadow .3s}
.tog{position:relative;display:flex;width:100%;border:1px solid var(--line);background:var(--seg);border-radius:12px;padding:4px;color:var(--ink)}
.tog .lbl{position:relative;z-index:1;flex:1;min-width:0;text-align:center;padding:10px 1px;font-weight:600;font-size:13.5px;letter-spacing:-.1px;color:var(--mute);white-space:nowrap;transition:color .25s}
.tog .ar{font-size:10px;vertical-align:1px}
.menu{flex:none;width:42px;height:42px;border:1px solid var(--line);background:var(--card);color:var(--ink);border-radius:10px;font-size:20px;line-height:1;padding:0}
#menu{position:absolute;top:calc(100% + 6px);left:12px;z-index:20;min-width:240px;padding:6px;background:var(--card);border:1px solid var(--line);border-radius:12px;box-shadow:0 10px 28px rgba(0,0,0,.28)}
#menu button{display:block;width:100%;text-align:left;border:0;background:none;color:var(--ink);padding:12px 14px;border-radius:8px;font-size:16px}
#menu button:hover,#menu button:focus-visible{background:var(--seg)}
.fns{display:flex;flex-wrap:wrap;gap:8px;margin-top:10px}
.fbtn.on{background:var(--acc);border-color:var(--acc);color:var(--acc-ink);font-weight:600}
.tog .lbl.on{color:var(--acc-ink);font-weight:800}
.tog .knob{position:absolute;top:4px;bottom:4px;left:4px;width:calc(50% - 4px);border-radius:9px;background:var(--acc);transition:left .25s;box-shadow:0 2px 6px rgba(0,0,0,.25)}
.tog[aria-checked=true] .knob{left:50%}
.sw.busy .knob{animation:blink .6s infinite}
.grp{display:flex;align-items:center;gap:8px;margin:18px 0 10px;padding:8px 12px;border:1px solid var(--line);border-left:4px solid var(--acc);border-radius:10px;background:var(--card)}
.grp:first-child{margin-top:0}
.grp b{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.grp.mod{border-left-color:var(--warn)}
.empty{color:var(--mute);padding:28px 16px;text-align:center;border:1px dashed var(--line);border-radius:16px;grid-column:1/-1}
footer{text-align:center;color:var(--mute);font-size:12px;padding:20px 16px 32px}
footer p{margin:10px 0 0}
label{display:block;font-size:14px;font-weight:600;margin:12px 0 4px}
input[type=text],input[type=password],input[type=number],select{width:100%;padding:11px;border:1px solid var(--line);border-radius:10px;background:var(--bg);color:var(--ink);font:inherit}
.pw{position:relative}
.pw input{padding-right:64px}
.pw button{position:absolute;right:6px;top:50%;transform:translateY(-50%);border:0;background:none;color:var(--acc);font-size:13px;font-weight:600}
.nets{display:grid;gap:6px;margin-top:10px}
.net{display:flex;align-items:center;gap:10px;width:100%;text-align:left;border:1px solid var(--line);background:var(--bg);color:var(--ink);border-radius:10px;padding:10px 12px}
.net.on{border-color:var(--acc);box-shadow:0 0 0 1px var(--acc) inset}
.net span{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.sig{font-size:12px;color:var(--mute)}
.msg{margin-top:10px;font-size:14px;padding:10px 12px;border-radius:10px;background:var(--seg)}
.msg.err{background:rgba(198,40,40,.12);color:var(--stop)}
.msg.ok{background:var(--ok-bg);color:var(--ok)}
.warnbox{margin:10px 0;font-size:14px;padding:10px 12px;border-radius:10px;border:1px solid var(--warn);background:rgba(214,154,45,.12)}
.prog{height:8px;background:var(--seg);border-radius:4px;overflow:hidden;margin-top:10px}
.prog i{display:block;height:100%;width:0;background:var(--acc);transition:width .2s}
.steps{margin-top:10px;font-size:14px}
.steps div{display:flex;gap:8px;padding:5px 0;border-top:1px solid var(--line)}
.steps div:first-child{border-top:0}
.steps span:first-child{width:1.4em;text-align:center;flex:none}
.steps .act{font-weight:600}.steps .skip{color:var(--mute)}
.kv{display:grid;grid-template-columns:auto 1fr;gap:4px 12px;font-size:14px;margin:8px 0}
.kv b{font-weight:600;color:var(--mute)}
.lrow{display:flex;align-items:center;gap:8px;padding:8px 0;border-top:1px solid var(--line);font-size:14px}
.lrow:first-child{border-top:0}
.lrow span:first-child{flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.pgrid{display:grid;grid-template-columns:auto 1fr;gap:6px 10px;align-items:center;font-size:14px}
.pgrid label{margin:0}
.step{display:inline-flex;align-items:center;justify-content:center;width:26px;height:26px;border-radius:50%;background:var(--acc);color:var(--acc-ink);font-size:14px;font-weight:700;margin-right:8px}
dialog{border:1px solid var(--line);border-radius:16px;background:var(--card);color:var(--ink);padding:16px;width:min(460px,calc(100vw - 32px));max-height:calc(100vh - 48px)}
dialog::backdrop{background:rgba(0,0,0,.45)}
.dlg-h{display:flex;align-items:center;justify-content:space-between;gap:8px;margin-bottom:6px}
.dlg-h b{font-size:18px}
.hint{color:var(--mute);font-size:14px;margin:8px 0 12px}
.newrow{border:1px solid var(--line);border-radius:12px;padding:12px;margin-top:10px;display:grid;gap:8px}
.fnchips{display:flex;flex-wrap:wrap;gap:6px;margin:4px 0 8px}
.fnchips .chip{cursor:pointer;font:inherit;font-size:13px;font-weight:600;color:inherit}
.fnchips .chip.on{background:var(--acc);color:var(--acc-ink);border-color:var(--acc)}
.pairpins{border-top:1px solid var(--line);padding-top:8px}
.newrow .row{justify-content:flex-end}
.searching{display:flex;align-items:center;gap:10px;color:var(--mute);font-size:14px;padding:14px;border:1px dashed var(--line);border-radius:12px}
.spin{width:16px;height:16px;border:2px solid var(--line);border-top-color:var(--acc);border-radius:50%;animation:rot 1s linear infinite;flex:none}
hr{border:0;border-top:1px solid var(--line);margin:14px 0}
.help .lg{display:grid;grid-template-columns:118px 1fr;gap:10px;align-items:start;padding:8px 0;border-top:1px solid var(--line);font-size:14px}
.help .lg:first-of-type{border-top:0}
.help .lg>span:first-child{justify-self:start}
.help ul{padding-left:20px;margin:6px 0 12px}
.help li{margin:4px 0}
.chip{display:inline-block;font-size:13px;font-weight:600;padding:6px 10px;border-radius:9px;background:var(--seg);border:1px solid var(--line);white-space:nowrap}
.chip.on{background:var(--acc);color:var(--acc-ink);border-color:var(--acc)}
.chip.red{color:var(--stop);border:2px solid var(--stop);background:transparent;box-shadow:0 0 0 2px var(--ring)}
.chip.redfill{background:var(--stop);color:#fff;border-color:var(--stop);box-shadow:0 0 0 3px var(--ring)}
.chip.okfill{background:var(--ok);color:var(--ok-ink);border-color:var(--ok)}
.chip.yellow{background:#f6c343;border-color:#f6c343;color:#000}
.chip.redborder{border:2px solid var(--stop);color:var(--stop);background:var(--card)}
.chip.blink{animation:blink .7s infinite}
.logrow{display:grid;grid-template-columns:auto 1fr;gap:10px;padding:7px 0;border-top:1px solid var(--line);font-size:14px}
.logrow:first-child{border-top:0}
.logrow time{font:13px ui-monospace,Consolas,monospace;color:var(--mute);white-space:nowrap}
.logrow.bad span{color:var(--stop)}
@keyframes rot{to{transform:rotate(360deg)}}
@keyframes blink{50%{opacity:.55}}
@media (max-width:480px){#ctext{display:none}h1{font-size:18px}}
</style>
</head>
<body>
<header>
  <button class="menu" id="menuBtn" onclick="toggleMenu(event)" aria-label="Menü" aria-haspopup="true" aria-expanded="false">☰</button>
  <button class="btn" id="back" onclick="go('')" hidden>← Zurück</button>
  <h1 id="title">🚂 Gartenbahn</h1>
  <nav id="menu" hidden>
    <button onclick="go('einstellungen')">⚙ Einstellungen</button>
    <button onclick="go('hilfe')">ℹ Hilfe &amp; Anzeigen</button>
    <button onclick="go('protokoll')">📋 Ereignisprotokoll</button>
  </nav>
  <span class="conn"><span class="dot" id="dot"></span><span id="ctext">Verbinde…</span></span>
  <button id="estop" onclick="estop()" title="Alle Züge sofort anhalten (Taste Esc)">NOTHALT</button>
</header>
<div id="alarm" role="alert" hidden><span>⚠ <b id="alarmT"></b><br>
  <small>Die Lok fährt womöglich weiter. NOTHALT erneut drücken – im Zweifel der Lok den Strom nehmen.
  Tipp: Handy direkt mit dem WLAN der Zentrale verbinden (http://192.168.4.1).</small></span>
  <button class="btn" onclick="estop()">NOTHALT erneut senden</button>
  <button class="btn" onclick="$('#alarm').hidden=true">Ausblenden</button></div>

<!-- ======================= Ersteinrichtung ======================= -->
<main id="vSetup" class="narrow" hidden>
  <div class="card">
    <h3>Willkommen! 👋</h3>
    <p class="mute">Die Zentrale wird zum ersten Mal gestartet. In zwei Schritten ist sie eingerichtet.</p>
  </div>
  <div class="card">
    <h3><span class="step">1</span>Gartenbahn-WLAN</h3>
    <p class="mute">Dieses WLAN spannt die Zentrale immer auf – auch ohne Heimnetz. Damit verbinden sich Handys und Slaves.</p>
    <label for="sApSsid">Name</label>
    <input type="text" id="sApSsid" maxlength="32" value="Gartenbahn">
    <label for="sApPass">Passwort (mind. 8 Zeichen)</label>
    <div class="pw"><input type="password" id="sApPass" maxlength="63" autocomplete="new-password"><button type="button" onclick="pwToggle(this)">zeigen</button></div>
    <label for="sApPass2">Passwort wiederholen</label>
    <div class="pw"><input type="password" id="sApPass2" maxlength="63" autocomplete="new-password" enterkeyhint="done"><button type="button" onclick="pwToggle(this)">zeigen</button></div>
    <div id="sPwHint" class="mute" style="min-height:1.3em;margin-top:4px"></div>
    <p class="mute">Dieses Passwort gilt auch für Updates per Arduino IDE und für das Notfall-WLAN der Loks.</p>
  </div>
  <div class="card">
    <h3><span class="step">2</span>Heimnetz <span class="mute">(optional)</span></h3>
    <p class="mute">Im Heimnetz erreichst du die Zentrale auch vom Sofa aus und kannst später Updates laden. Die Bahn funktioniert aber auch ohne.</p>
    <div id="sPick"></div>
  </div>
  <div class="card">
    <div id="sMsg"></div>
    <button type="button" class="btn pri big" id="sSave" style="width:100%" onclick="saveSetup()">Speichern und starten</button>
  </div>
</main>

<!-- ======================= Fahrbetrieb ======================= -->
<div id="vMain" hidden>
<main>
  <div class="sec"><h2>Züge</h2><button class="btn pri" onclick="openAddMenu()">+ Hinzufügen</button></div>
  <div class="grid" id="locos"></div>
  <div class="sec" style="margin-top:28px"><h2>Weichen</h2><button class="btn pri" onclick="openAddSwitch()">+ Weiche</button></div>
  <div id="switches"></div>
</main>
<footer>
  <p>☰ = Menü (Einstellungen, Hilfe, Protokoll) · ⓘ = Info &amp; Bearbeiten · Stop = Bremsen mit Rampe · Nothalt = sofort aus · Esc = Nothalt alle</p>
  <p id="up"></p>
</footer>
</div>

<!-- ======================= Einstellungen ======================= -->
<main id="vSettings" class="narrow" hidden>
  <div class="row wrap" style="margin-bottom:16px">
    <button class="btn big" style="flex:1" onclick="go('hilfe')">ℹ Hilfe &amp; Anzeigen</button>
    <button class="btn big" style="flex:1" onclick="go('protokoll')">📋 Ereignisprotokoll</button>
  </div>
  <div class="sec"><h2>Darstellung</h2></div>
  <div class="card">
    <div class="seg" id="themeSeg">
      <button data-t="system" onclick="setTheme('system')">🖥 System</button>
      <button data-t="light" onclick="setTheme('light')">☀ Hell</button>
      <button data-t="dark" onclick="setTheme('dark')">🌙 Dunkel</button>
    </div>
    <p class="mute" style="margin-bottom:0">„System“ folgt der Einstellung deines Handys bzw. PCs. Die Wahl gilt nur für dieses Gerät.</p>
  </div>
  <div class="sec"><h2>Bedienung</h2></div>
  <div class="card">
    <div class="seg" id="expSeg">
      <button data-x="0" onclick="setExpert(false)">🚂 Standard</button>
      <button data-x="1" onclick="setExpert(true)">🔧 Experte</button>
    </div>
    <p class="mute" style="margin-bottom:0"><b>Experte</b> zeigt zusätzlich: PWM-Frequenz und Anfahr-/Bremszeit der Loks,
      Pins ändern (Loks, Weichen, Umschaltrelais). Im Standardmodus sind diese Einstellungen nur sichtbar, nicht änderbar.
      Die Wahl gilt nur für dieses Gerät – z.&nbsp;B. Experte auf deinem Handy, Standard auf dem Tablet der Kinder.</p>
  </div>
  <div class="sec"><h2>Weichen-Hardware</h2></div>
  <div class="card">
    <h3>Zentrale</h3>
    <div class="kv"><b>Status-LED</b><span id="hwLed"></span><b>Umschaltrelais</b><span id="hwPol"></span><b>Freie Pins</b><span id="hwFree"></span></div>
    <button class="btn xp" onclick="editPolarity(0)">Umschaltrelais-Pin ändern</button>
  </div>
  <div class="card">
    <div class="row"><h3 style="flex:1;margin:0">Weichenmodule</h3><button class="btn pri" onclick="openPair('switch')">+ Modul</button></div>
    <p class="mute">Ein Weichenmodul ist ein weiterer WEMOS D1 Mini ESP32 mit dem Slave-Sketch, der per Funk weitere Weichen schaltet – praktisch, wenn die Pins der Zentrale belegt sind oder Weichen weit entfernt liegen.</p>
    <div id="modList"></div>
  </div>

  <div class="sec" style="margin-top:28px"><h2>Netzwerk</h2></div>
  <div class="card">
    <h3>Gartenbahn-WLAN</h3>
    <div class="kv"><b>Name</b><span id="nAp"></span><b>Kanal</b><span id="nCh"></span></div>
    <label for="eApSsid">Neuer Name</label>
    <input type="text" id="eApSsid" maxlength="32">
    <label for="eApPass">Neues Passwort <span class="mute">(leer lassen = unverändert)</span></label>
    <div class="pw"><input type="password" id="eApPass" maxlength="63" autocomplete="new-password"><button type="button" onclick="pwToggle(this)">zeigen</button></div>
    <label for="eApPass2">Neues Passwort wiederholen</label>
    <div class="pw"><input type="password" id="eApPass2" maxlength="63" autocomplete="new-password"><button type="button" onclick="pwToggle(this)">zeigen</button></div>
  </div>
  <div class="card">
    <h3>Heimnetz</h3>
    <div class="kv"><b>Status</b><span id="nHome"></span></div>
    <div class="row wrap" style="margin-top:8px">
      <button class="btn" onclick="showPick()">Heimnetz ändern</button>
      <button class="btn" id="homeDel" onclick="homeMode='none';$('#ePick').hidden=true;$('#homeNote').textContent='Heimnetz wird beim Speichern entfernt.'">Heimnetz entfernen</button>
    </div>
    <p class="mute" id="homeNote"></p>
    <div id="ePick" hidden></div>
  </div>
  <div class="card">
    <button class="btn pri" onclick="saveNet()">Netzwerk speichern &amp; neu starten</button>
    <div id="eMsg"></div>
  </div>

  <div class="sec" style="margin-top:28px"><h2>Sicherheit</h2></div>
  <div class="card">
    <h3>Funk-Schlüssel</h3>
    <p class="mute">Alle Funkbefehle zwischen Zentrale, Loks und Weichenmodulen werden mit diesem Schlüssel signiert –
    fremde Geräte können deine Bahn nicht steuern. Er wurde bei der Ersteinrichtung zufällig erzeugt und beim Koppeln
    verschlüsselt an die Geräte übertragen. Er ist nirgends im Klartext lesbar.</p>
    <div class="kv"><b>Schlüssel-ID</b><span id="kId"></span><b>Herkunft</b><span id="kMode"></span></div>
    <div class="row wrap"><button class="btn" onclick="showRekey()">Funk-Schlüssel ändern …</button></div>
    <div id="rekeyBox" hidden>
      <div class="warnbox">⚠ <b>Achtung:</b> Alle <b>eingeschalteten</b> Loks und Module bekommen den neuen Schlüssel automatisch.
      Geräte, die gerade <b>aus</b> sind, verlieren ihre Kopplung und müssen danach mit „+ Hinzufügen → Lok“ neu gekoppelt werden.
      Alle Loks halten kurz an.</div>
      <button class="btn pri" onclick="rekey('random')">Neuen zufälligen Schlüssel erzeugen (empfohlen)</button>
      <p class="mute" style="margin-top:14px">… oder aus einem eigenen Funk-Passwort ableiten (mind. 12 Zeichen):</p>
      <div class="pw"><input type="password" id="kP1" maxlength="63" autocomplete="new-password" placeholder="Funk-Passwort"><button type="button" onclick="pwToggle(this)">zeigen</button></div>
      <div class="pw" style="margin-top:8px"><input type="password" id="kP2" maxlength="63" autocomplete="new-password" placeholder="Funk-Passwort wiederholen"><button type="button" onclick="pwToggle(this)">zeigen</button></div>
      <button class="btn" style="margin-top:8px" onclick="rekey('pass')">Aus Passwort übernehmen</button>
    </div>
    <div id="kMsg"></div>
  </div>
  <div class="card">
    <h3>Gespeicherte Passwörter</h3>
    <p class="mute">WLAN-Passwörter und der Funk-Schlüssel liegen <b>verschlüsselt</b> im Flash der Geräte. Der Schlüssel dafür ist an
    den jeweiligen Chip gebunden – ein kopierter Speicherinhalt ist auf einem anderen Board unbrauchbar. Über die Weboberfläche und
    den seriellen Monitor sind sie nicht auslesbar. Hinweis: Wer ein Board in die Hand bekommt, könnte mit Fachwissen den Speicher
    desselben Chips auslesen; dagegen hilft nur die (unumkehrbare) Flash-Verschlüsselung des ESP32.</p>
  </div>

  <div class="sec" style="margin-top:28px"><h2>Firmware</h2></div>
  <div class="card" id="ghCard">
    <h3>Update von GitHub</h3>
    <p class="mute">Die Zentrale holt die neueste Version selbst von GitHub – <b>nur auf Knopfdruck</b> und nur über das Heimnetz.
    Installiert wird ausschließlich ein Paket mit <b>gültiger Signatur des Herausgebers</b> (Schlüssel <code id="ghKey"></code>) und nur,
    wenn es neuer ist. Danach werden alle eingeschalteten Loks und Weichenmodule automatisch aktualisiert.</p>
    <div id="ghBox"></div>
  </div>
  <div class="card">
    <h3>Update</h3>
    <div class="kv"><b>Zentrale</b><span id="fZ"></span><b>Slave-Firmware</b><span id="fL"></span></div>
    <p class="mute">Update-Paket (<code>Gartenbahn-x.y.z.gbu</code>) auswählen und auf <b>Alles aktualisieren</b> tippen. Die Zentrale
    aktualisiert zuerst alle eingeschalteten Loks und Weichenmodule und danach sich selbst. Alle Loks halten dabei an.
    <b>Diese Seite bis zum Ende offen lassen</b> (etwa 1–2 Minuten pro Gerät).</p>
    <div class="row wrap"><input type="file" id="fileP"><button class="btn pri" id="pkgGo" onclick="runPkg()" disabled>Alles aktualisieren</button></div>
    <div id="pkgInfo"></div>
    <div id="pkgSteps" class="steps" hidden></div>
    <div id="lList" style="margin-top:12px"></div>
  </div>
  <div class="card xp">
    <h3>Einzelne Dateien (.bin)</h3>
    <p class="mute">Für Entwickler: einzelne <code>.bin</code>-Dateien aus der Arduino IDE (Sketch → Kompilierte Binärdatei exportieren).
    Achtung: Ein Update der Zentrale löscht die gespeicherte Slave-Firmware.</p>
    <b>Zentrale</b>
    <div class="row wrap"><input type="file" id="fileZ" accept=".bin"><button class="btn" onclick="upZ()">Hochladen</button></div>
    <div class="prog" id="progZ" hidden><i></i></div>
    <div id="msgZ"></div>
    <b style="display:block;margin-top:12px">Slaves (Loks &amp; Weichenmodule)</b>
    <div class="row wrap"><input type="file" id="fileL" accept=".bin"><button class="btn" onclick="upL()">Hochladen</button></div>
    <div class="prog" id="progL" hidden><i></i></div>
    <div id="msgL"></div>
    <button class="btn" id="updAll" style="margin-top:10px" onclick="startDevUpdate({all:1})">Alle Slaves aktualisieren</button>
  </div>

  <div class="sec" style="margin-top:28px"><h2>System</h2></div>
  <div class="card">
    <div class="row wrap">
      <button class="btn" onclick="if(confirm('Zentrale neu starten?'))api('/api/reboot',{}).then(()=>wait('Zentrale startet neu …'))">Neu starten</button>
      <button class="btn red" onclick="factory()">Werkseinstellungen</button>
    </div>
    <div id="sysMsg"></div>
  </div>
</main>

<!-- ======================= Hilfe & Anzeigen ======================= -->
<main id="vHelp" class="narrow help" hidden>
  <div class="card">
    <h3>Status einer Lok oder eines Weichenmoduls</h3>
    <div class="lg"><span class="pill ok">Online</span><span>Verbunden, alles in Ordnung.</span></div>
    <div class="lg"><span class="pill">Offline</span><span>Seit über 2,5 s keine Meldung. Die Karte wird <b>grau</b>, Bedienknöpfe sind gesperrt.
      Eine Lok hält in diesem Fall selbst nach 2 s an (Failsafe).</span></div>
    <div class="lg"><span class="pill warn">Gesperrt</span><span>Die Lok hatte die Verbindung verloren oder wurde neu gestartet und fährt nicht von selbst wieder los.
      „■ Stop“ antippen oder den Regler auf 0 – dann ist sie wieder freigegeben.</span></div>
    <div class="lg"><span class="pill warn">Verbinde…</span><span>Gerät wurde gerade hinzugefügt und hat sich noch nicht mit dem Funk-Schlüssel gemeldet.</span></div>
    <div class="lg"><span class="pill warn">Update läuft…</span><span>Das Gerät lädt gerade neue Firmware und startet danach neu.</span></div>
    <div class="lg"><span class="pill warn">Schlüssel falsch</span><span>Das Gerät funkt mit einem alten Funk-Schlüssel (z. B. war es beim Schlüsselwechsel aus).
      Es setzt sich nach 30 s selbst zurück und erscheint dann unter „+ Hinzufügen → Lok“ – dort neu koppeln.</span></div>
    <div class="lg"><span class="pill upd">Update</span><span>Für diese Lok ist eine neuere Firmware gespeichert (Einstellungen → Firmware).</span></div>
  </div>
  <div class="card">
    <h3>Fahren</h3>
    <div class="lg"><span class="chip on">Vor ▶</span><span>Grün hinterlegt = aktive Fahrtrichtung. Bleibt aktiv, bis du etwas anderes wählst.</span></div>
    <div class="lg"><span class="chip">■ Stop</span><span>Bremst über die Rampe bis zum Stillstand.</span></div>
    <div class="lg"><span class="chip red">⛔ Nothalt</span><span>Nur diese Lok sofort aus, ohne Rampe. Blinkt rot, solange der Nothalt gesendet wird.</span></div>
    <div class="lg"><span class="chip redfill">NOTHALT</span><span>Oben rechts (oder Taste Esc): <b>alle</b> Loks sofort aus. Blinkt während des Nothalts.</span></div>
    <div class="lg"><span class="chip yellow">💡 Licht an</span><span>Gelb = Licht an. Bleibt an, bis du es wieder ausschaltest.</span></div>
    <div class="lg"><span class="chip on">Fahrstandlicht</span><span>Zusatzfunktion (eingerichtet über ⓘ an der Lok). Rot hinterlegt = an.
      Funktionen mit „aus bei Nothalt“ (z. B. Rauch) gehen bei Nothalt und Verbindungsverlust automatisch aus.</span></div>
    <p class="mute">„Ist: 40 % vorwärts“ zeigt, was die Lok gerade wirklich tut (inkl. Rampe). Der Balken darüber ebenso.</p>
  </div>
  <div class="card">
    <h3>Weichen</h3>
    <div class="lg"><span class="chip on">Rechts ▶</span><span>Die grüne Markierung zeigt die zuletzt geschaltete Stellung. Antippen schaltet um.
      Die Stellung bleibt auch nach einem Neustart gespeichert.</span></div>
    <div class="lg"><span class="chip on blink">◀ Links</span><span>Pulsiert = Weiche wird gerade geschaltet (Impuls läuft).</span></div>
    <div class="lg"><span class="chip redborder">nicht geschaltet!</span><span><b>Rot umrandet</b>: Die Weiche konnte nicht geschaltet werden, meist weil ihr
      Weichenmodul offline ist. Der Schalter springt auf die letzte sichere Stellung zurück.</span></div>
    <p class="mute">Bei mehreren Anschlussorten sind die Weichen gruppiert: grüner Balken = Zentrale, gelber Balken = Weichenmodul.
    Über ⓘ im Balken lässt sich das Modul bearbeiten oder entfernen.</p>
  </div>
  <div class="card">
    <h3>Verbindungsverlust – was passiert?</h3>
    <ul class="mute">
      <li><b>Lok:</b> nach 2 s ohne Befehl sofortiger Halt, nach 3 s sucht sie die Zentrale auf allen Kanälen. Danach bleibt sie „Gesperrt“, bis du sie freigibst.</li>
      <li><b>Zentrale:</b> setzt Fahrtrichtung und Geschwindigkeit einer verlorenen Lok auf Stop – sie fährt nach der Rückkehr nicht von selbst los.</li>
      <li><b>Weichenmodul offline:</b> Weichen an diesem Modul werden nicht geschaltet und rot markiert.</li>
      <li><b>Handy verliert die Verbindung:</b> oben rechts wird der Punkt <span style="color:var(--stop)">●</span> rot („Keine Verbindung“). Die Loks fahren mit den letzten Befehlen weiter – im Zweifel NOTHALT, sobald die Verbindung wieder da ist.</li>
      <li><b>2 Minuten keine Zentrale:</b> Lok/Modul öffnet das Notfall-WLAN „Lok-XXXXXX“ (Passwort wie dein Gartenbahn-WLAN).</li>
    </ul>
  </div>
  <div class="card">
    <h3>LEDs an den Boards</h3>
    <b>Zentrale</b>
    <ul class="mute"><li>an: mindestens eine Lok verbunden</li><li>blinkt langsam: keine Lok verbunden</li>
      <li>blinkt schnell: Nothalt</li><li>kurzes Blitzen: Ersteinrichtung (WLAN „Gartenbahn-Setup“)</li></ul>
    <b>Lok / Weichenmodul</b>
    <ul class="mute"><li>an: verbunden und gekoppelt</li><li>blinkt schnell: Kopplungsmodus (noch nicht hinzugefügt)</li>
      <li>blinkt langsam: sucht die Zentrale</li><li>Doppelblitz: Notfall-WLAN aktiv</li><li>flackert: „Blinken“ wurde angetippt</li></ul>
  </div>
  <div class="card">
    <h3>Fehlersuche</h3>
    <ul class="mute">
      <li><b>Lok erscheint nicht bei „+ Hinzufügen → Lok“:</b> LED muss schnell blinken. Blinkt sie langsam/an, ist sie schon gekoppelt
        (ggf. im seriellen Monitor <code>reset</code> eingeben oder im Notfall-WLAN „Kopplung löschen“).</li>
      <li><b>Lok fährt nicht los:</b> Status „Gesperrt“? → Stop antippen. Status „Offline“? → Reichweite/Akku prüfen.</li>
      <li><b>Weiche schaltet falsch herum:</b> Umschaltrelais-Pin prüfen (Einstellungen → Weichen-Hardware) oder Verdrahtung tauschen.</li>
      <li><b>Handy fliegt aus dem WLAN:</b> Android fragt „Kein Internet – verbunden bleiben?“ → Ja.</li>
      <li><b>Seite lädt im Heimnetz nicht (oft Chrome):</b> Der Browser macht aus <code>http://</code> heimlich <code>https://</code> – das kann
        die Zentrale nicht. Adresse komplett mit <code>http://</code> eintippen, Inkognito-Tab testen, unter Datenschutz → Sicherheit
        „Immer sichere Verbindungen verwenden“ ausschalten, gemerkte Regel unter <code>chrome://net-internals/#hsts</code> löschen
        („Delete domain security policies“ mit der IP) und Chrome neu starten. Anderer Browser (z.&nbsp;B. Opera) als Gegenprobe.</li>
      <li><b>gartenbahn.local geht nicht:</b> Manche Android-Handys kennen diese Namen nicht – dann die IP nehmen
        (steht unter Einstellungen → Heimnetz). Tipp: im Router eine feste IP für die Zentrale vergeben.</li>
      <li><b>Was ist wann passiert?</b> → Menü ☰ (oben links) → Ereignisprotokoll.</li>
      <li><b>Zusatzfunktion schaltet nicht:</b> ⓘ an der Lok – steht dort „wird übertragen“, ist die Lok noch nicht erreichbar.
        Verbraucher immer über Transistor/Relais anschließen, ein ESP32-Pin liefert nur wenige mA.</li>
    </ul>
  </div>
</main>

<!-- ======================= Ereignisprotokoll ======================= -->
<main id="vLog" class="narrow" hidden>
  <div class="card">
    <p class="mute">Die letzten 60 Ereignisse der Zentrale, neueste oben. Uhrzeiten nach der Uhr dieses Geräts.
    Das Protokoll wird beim Neustart der Zentrale geleert.</p>
    <div id="logList"></div>
  </div>
</main>

<dialog id="pairdlg">
  <div class="dlg-h"><b>Gerät hinzufügen</b><button class="btn" onclick="closePair()">✕</button></div>
  <p class="hint">Board mit dem Slave-Sketch einschalten. Nach wenigen Sekunden erscheint es hier (Status-LED blinkt schnell).
  Wähle, ob es eine <b>Lok</b> oder ein <b>Weichenmodul</b> wird. „Blinken“ zeigt, welches Board gemeint ist.</p>
  <div id="newlist"></div>
</dialog>

<dialog id="dlg">
  <div class="dlg-h"><b id="dlgTitle"></b><button class="btn" onclick="$('#dlg').close()">✕</button></div>
  <div id="dlgBody"></div>
</dialog>

<script>
const $=(s,r=document)=>r.querySelector(s);
const $$=(s,r=document)=>[...r.querySelectorAll(s)];
let S={locos:[],modules:[],switches:[],new:[],safe:[],estop:false,up:0,net:{}};
const hold={},last={},tmr={};
let view='',homeMode='keep',pairRole='loco';

/* ---------- Verbindung zur Zentrale ----------
   Jede Anfrage hat eine Zeitgrenze. Fahr-, Weichen- und Nothalt-Befehle setzen nur einen
   Zustand (z. B. „Tempo 30“, „Stop“) und dürfen deshalb gefahrlos wiederholt werden, bis die
   Zentrale sie bestätigt. Stop und Nothalt werden besonders hartnäckig wiederholt; kommen sie
   trotzdem nicht an, erscheint eine große Warnung. */
function fetchT(path,opt,ms){
  const ac=window.AbortController?new AbortController():null;
  const t=setTimeout(()=>ac&&ac.abort(),ms);
  return fetch(path,Object.assign({},opt,ac?{signal:ac.signal}:{})).finally(()=>clearTimeout(t));
}
const sleepMs=ms=>new Promise(r=>setTimeout(r,ms));
const RETRY=/^\/api\/(loco|estop|switch)$/;     // nur Befehle, die einen Zustand setzen
const gen={};                                     // neuerer Befehl für dieselbe Lok -> alte Wiederholungen verwerfen
// o.key: Gruppe (z. B. 'l3'); o.crit: Stop/Nothalt – bis zu 12 s wiederholen, sonst Warnung
async function api(path,args,o){
  o=o||{};
  const retry=RETRY.test(path),until=Date.now()+(o.crit?12000:retry?6000:0);
  let g;if(o.key){g=gen[o.key]=(gen[o.key]||0)+1;}
  let r,n=0;
  const stale=()=>o.key&&gen[o.key]!==g;
  for(;;){
    n++;
    if(n>1&&stale())return {ok:false,error:'durch neueren Befehl ersetzt',stale:true};   // direkt vor jedem neuen Versuch prüfen
    try{
      const resp=await fetchT(path,{method:'POST',body:new URLSearchParams(args)},o.crit?2000:3000);
      r=await resp.json().catch(()=>({ok:resp.ok}));
      linkStat(true);
      break;                                       // Antwort erhalten (auch eine Fehlermeldung der Zentrale)
    }catch(e){
      linkStat(false);
      r={ok:false,error:'Keine Verbindung zur Zentrale',lost:true};
      if(!retry||Date.now()>=until)break;
      await sleepMs(Math.min(150*n,600));
    }
  }
  if(o.crit){if(r.lost)alarm(o.crit);else if(r.ok)alarmOff(o.crit);}
  refresh();
  return r;
}
function alarm(what){
  const a=$('#alarm');a.dataset.what=what;
  $('#alarmT').textContent=what+' ist NICHT bei der Zentrale angekommen!';
  a.hidden=false;
}
function alarmOff(what){const a=$('#alarm');if(!a.hidden&&(!what||a.dataset.what===what||what==='NOTHALT'))a.hidden=true;}
// Verbindungsqualität aus den letzten 12 Anfragen
const link=[];
function linkStat(ok){link.push(ok);if(link.length>12)link.shift();}
let refreshing=false;
async function refresh(){
  if(refreshing)return;refreshing=true;
  try{
    const r=await fetchT('/api/state',{cache:'no-store'},3000);
    if(!r.ok)throw 0;
    S=await r.json();
    linkStat(true);
    // Neue Firmware auf der Zentrale (z. B. nach Update) -> Seite neu laden, damit die
    // Oberfläche zur Firmware passt. Nicht während ein Dialog offen ist.
    if(S.build){
      if(!window.gbBuild)window.gbBuild=S.build;
      else if(S.build!==window.gbBuild&&!anyDialogOpen()&&!pkgBusy){location.reload();return;}
    }
    stopWatch();
    render();
  }catch(e){linkStat(false);}
  finally{refreshing=false;conn();}
}
function conn(){
  const n=link.length,bad=link.filter(x=>!x).length,tail=link.slice(-3);
  const down=n>=3&&tail.every(x=>!x)||n&&!link[n-1]&&n<3;
  const weak=!down&&bad>=2;
  $('#dot').className='dot'+(down?'':weak?' warn':' ok');
  $('#ctext').textContent=down?'Keine Verbindung':weak?'Verbindung schwach':'Verbunden';
  $('#dot').parentNode.title=n?`${n-bad} von ${n} Anfragen ok`:'';
}
(async function loop(){await refresh();setTimeout(loop,500);})();
const esc=s=>String(s).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const newer=(a,b)=>{const x=(a||'0').split('.').map(Number),y=(b||'0').split('.').map(Number);for(let i=0;i<3;i++){if((x[i]||0)!==(y[i]||0))return (x[i]||0)>(y[i]||0);}return false;};
function msg(sel,text,cls){const e=$(sel);if(e)e.innerHTML=text?`<div class="msg ${cls||''}">${esc(text)}</div>`:'';}
function pwToggle(b){const i=b.previousElementSibling;i.type=i.type==='password'?'text':'password';b.textContent=i.type==='password'?'zeigen':'verbergen';}
function anyDialogOpen(){return $('#pairdlg').open||$('#dlg').open;}

/* ---------- Pins ---------- */
const DN={26:'D0',22:'D1',21:'D2',17:'D3',16:'D4',18:'D5',19:'D6',23:'D7',5:'D8'};
const pl=p=>DN[p]?`${DN[p]} (IO${p})`:`IO${p}`;
const mod=id=>S.modules.find(m=>m.id===id);
const srcName=src=>src===0?'Zentrale':((mod(src)||{}).name||('Modul '+src));
function usedPins(src,ignoreId){
  const u=new Set();
  if(src===0){u.add(S.zled);u.add(S.zpol);}else{const m=mod(src);if(m){u.add(m.pol);u.add(m.led);}}
  S.switches.forEach(s=>{if(s.src===src&&s.id!==ignoreId)u.add(s.pin);});
  return u;
}
const freePins=(src,ignoreId)=>S.safe.filter(p=>!usedPins(src,ignoreId).has(p));
const pinOptions=(list,sel)=>list.map(p=>`<option value="${p}"${p===sel?' selected':''}>${pl(p)}</option>`).join('');

/* ---------- Dialog ---------- */
function openDlg(title,html){$('#dlgTitle').textContent=title;$('#dlgBody').innerHTML=html;if(!$('#dlg').open)$('#dlg').showModal();}
function closeDlg(){$('#dlg').close();}

/* ---------- Ansichten ---------- */
function go(v){closeMenu();location.hash=v;}
function toggleMenu(e){
  e.stopPropagation();
  const m=$('#menu'),open=m.hidden;
  m.hidden=!open;$('#menuBtn').setAttribute('aria-expanded',open);
  if(open)m.querySelector('button').focus();
}
function closeMenu(){const m=$('#menu');if(m&&!m.hidden){m.hidden=true;$('#menuBtn').setAttribute('aria-expanded','false');}}
document.addEventListener('click',e=>{if(!e.target.closest('#menu'))closeMenu();});
window.addEventListener('hashchange',render);
const VIEWS={'#einstellungen':'settings','#hilfe':'help','#protokoll':'log'};
const TITLES={setup:'🚂 Einrichtung',settings:'Einstellungen',help:'Hilfe & Anzeigen',log:'Ereignisprotokoll',main:'🚂 Gartenbahn'};
function render(){
  const v=S.setup?'setup':(VIEWS[location.hash]||'main');
  if(v!==view){
    view=v;
    $('#vSetup').hidden=v!=='setup';$('#vMain').hidden=v!=='main';$('#vSettings').hidden=v!=='settings';
    $('#vHelp').hidden=v!=='help';$('#vLog').hidden=v!=='log';
    $('#back').hidden=v==='main'||v==='setup';
    $('#back').onclick=()=>{if(history.length>1)history.back();else go('');};
    $('#menuBtn').hidden=v!=='main';
    closeMenu();
    $('#estop').hidden=v==='setup';
    $('#title').textContent=TITLES[v];
    if(v==='setup')initPicker('#sPick');
    if(v==='settings'){homeMode='keep';$('#ePick').hidden=true;$('#homeNote').textContent='';$('#eApSsid').value=S.net.ap||'';$('#rekeyBox').hidden=true;}
    if(v==='log')loadLog();
    window.scrollTo(0,0);
  }
  if(v==='main'){renderLocos();renderSwitches();}
  if(v==='settings')renderSettings();
  renderNew();
  $('#estop').classList.toggle('on',!!S.estop);
  const m=Math.floor(S.up/60);
  $('#up').textContent='Zentrale '+(S.fw||'')+' · läuft seit '+Math.floor(m/60)+' h '+(m%60)+' min';
}

/* ---------- Züge ---------- */
function locoTpl(l){
  const i=l.id;
  return `<div class="card" id="l${i}">
  <div class="row"><span class="name"></span><span class="pill upd" hidden>Update</span><span class="pill st"></span>
    <button class="ib" onclick="locoInfo(${i})" title="Info &amp; Bearbeiten">i</button></div>
  <div class="speed"><span class="v">0</span><small> %</small></div>
  <div class="bar"><i></i></div>
  <div class="info"></div>
  <input type="range" min="0" max="100" step="1" value="0" aria-label="Geschwindigkeit"
    oninput="spd(${i},this.value)" onchange="spd(${i},this.value,1)">
  <div class="seg dir">
    <button data-d="-1" onclick="setDir(${i},-1)">◀ Rück</button>
    <button data-d="0" class="stp" onclick="setDir(${i},0)" title="Bremsen mit Rampe">■ Stop</button>
    <button data-d="1" onclick="setDir(${i},1)">Vor ▶</button>
  </div>
  <div class="foot">
    <button class="btn light" onclick="toggleLight(${i})" aria-pressed="false">💡 Licht <b>aus</b></button>
    <button class="btn red nh" onclick="locoStop(${i})" title="Sofort anhalten, ohne Rampe">⛔ Nothalt</button>
  </div>
  <div class="fns" hidden></div>
</div>`;
}
function renderLocos(){
  const box=$('#locos'),key=S.locos.map(l=>l.id).join(',');
  if(box.dataset.key!==key){
    box.dataset.key=key;
    box.innerHTML=S.locos.length?S.locos.map(locoTpl).join(''):
      '<div class="empty">Noch keine Lok gekoppelt.<br>Lok einschalten und oben auf „+ Hinzufügen“ → Lok tippen.</div>';
  }
  S.locos.forEach(updLoco);
}
function devStatus(d){
  const upd=d.upd===2;
  return {text:upd?'Update läuft…':d.pairing?'Verbinde…':d.keyBad?'Schlüssel falsch':!d.online?'Offline':d.latched?'Gesperrt':'Online',
          cls:upd||d.pairing||d.keyBad||(d.online&&d.latched)?' warn':d.online?' ok':''};
}
function updLoco(l){
  const c=$('#l'+l.id);if(!c)return;
  c.classList.toggle('off',!l.online);
  $('.name',c).textContent=l.name;
  const p=$('.st',c),st=devStatus(l);
  p.textContent=st.text;p.className='pill st'+st.cls;
  p.title=l.latched?'Verbindung war weg – Regler auf 0 oder Stop gibt die Lok wieder frei':'';
  $('.upd',c).hidden=!(S.slavefw&&newer(S.slavefw,l.fw))||l.upd===2;
  if(!(hold[l.id]>Date.now())){const sv=pending('s'+l.id,l.speed);$('input',c).value=sv;$('.v',c).textContent=sv;}
  l.dir=pending('d'+l.id,l.dir);l.light=pending('l'+l.id,!!l.light);
  const ist=Math.round(l.pwm/2.55);
  $('.bar i',c).style.width=ist+'%';
  $('.info',c).textContent=l.online?('Ist: '+ist+' % '+(l.adir>0?'vorwärts':l.adir<0?'rückwärts':'')):'';
  c.querySelectorAll('.dir button').forEach(b=>{const on=+b.dataset.d===l.dir;b.classList.toggle('on',on);b.setAttribute('aria-pressed',on);});
  const lb=$('.light',c);
  lb.classList.toggle('on',l.light);lb.setAttribute('aria-pressed',l.light);$('b',lb).textContent=l.light?'an':'aus';
  $('.nh',c).classList.toggle('on',!!l.estop);
  c.querySelectorAll('input,.dir button,.light').forEach(e=>e.disabled=!l.online);
  // Zusatzfunktionen
  const fb=$('.fns',c),fl=l.fn||[],fk=fl.map(f=>f.n).join('|');
  if(fb.dataset.key!==fk){
    fb.dataset.key=fk;fb.hidden=!fl.length;
    fb.innerHTML=fl.map((f,k)=>`<button class="btn fbtn" onclick="toggleFn(${l.id},${k})"></button>`).join('');
    fl.forEach((f,k)=>{fb.children[k].textContent=f.n;});
  }
  fl.forEach((f,k)=>{
    f.on=pending('f'+l.id+'_'+k,!!f.on);
    const b=fb.children[k];if(!b)return;
    b.classList.toggle('on',f.on);b.setAttribute('aria-pressed',f.on);b.disabled=!l.online;
  });
}
const loco=id=>S.locos.find(l=>l.id===id);
function spd(id,v,fin){
  hold[id]=Date.now()+1500;setPending('s'+id,v);   // Regler hält den Wert, bis die Zentrale ihn bestätigt
  $('#l'+id+' .v').textContent=v;
  clearTimeout(tmr[id]);
  const go=()=>{last[id]=Date.now();api('/api/loco',{id,speed:v},{key:'s'+id});};
  const wait=150-(Date.now()-(last[id]||0));
  if(fin||wait<=0)go();else tmr[id]=setTimeout(go,wait);
}
// Getippte Zustände halten, bis die Zentrale sie bestätigt hat (kein Zurückspringen)
const pend={};
function setPending(k,v){pend[k]={v,t:Date.now()+7000};}
// Stop/Nothalt: laufende Wiederholungen von Tempo- und Richtungsbefehlen dieser Lok verwerfen
// und 4 s lang aufpassen: Steht die Lok danach wieder auf Fahrt (verspäteter alter Befehl),
// Stop sofort erneut senden.
const guard={};
function cancelLoco(id){['s','d'].forEach(p=>{gen[p+id]=(gen[p+id]||0)+1;});delete pend['s'+id];clearTimeout(tmr[id]);guard[id]=Date.now()+4000;}
function stopWatch(){
  S.locos.forEach(l=>{
    if(guard[l.id]>Date.now()&&l.dir!==0){guard[l.id]=0;api('/api/loco',{id:l.id,dir:0},{key:'d'+l.id,crit:'STOP für '+l.name});}
  });
}
function pending(k,server){const p=pend[k];if(!p)return server;if(p.v===server||p.t<Date.now()){delete pend[k];return server;}return p.v;}
function setDir(id,d){
  setPending('d'+id,d);const l=loco(id);
  const args={id,dir:d};
  if(d===0){cancelLoco(id);hold[id]=0;if(l)l.speed=0;}   // Stop: Regler sofort auf 0, verzögerte Reglerbefehle verwerfen
  else{                                                  // bewusst losfahren beendet die Stop-Überwachung
    guard[id]=0;
    const r=$('#l'+id+' input');                         // Tempo vom Regler gleich mitschicken: ein Befehl statt zwei
    if(r){const v=+r.value;args.speed=v;setPending('s'+id,v);clearTimeout(tmr[id]);if(l)l.speed=v;}
  }
  if(l){l.dir=d;updLoco(l);}
  const nm=l?l.name:'Lok '+id;
  api('/api/loco',args,d===0?{key:'d'+id,crit:'STOP für '+nm}:{key:'d'+id});
}
function toggleLight(id){const l=loco(id);if(!l)return;const v=!l.light;setPending('l'+id,v);l.light=v;updLoco(l);api('/api/loco',{id,light:v?1:0},{key:'li'+id});}
function locoStop(id){
  const l=loco(id);
  setPending('d'+id,0);cancelLoco(id);
  if(l){l.speed=0;l.dir=0;l.estop=true;hold[id]=0;fnStopOff(l);updLoco(l);}
  api('/api/loco',{id,estop:1},{crit:'NOTHALT für '+(l?l.name:'Lok '+id)});
}
// Funktionen mit "bei Nothalt aus" sofort als aus anzeigen
function fnStopOff(l){(l.fn||[]).forEach((f,k)=>{if(f.o){f.on=false;setPending('f'+l.id+'_'+k,false);}});}
function estop(){
  S.locos.forEach(l=>{setPending('d'+l.id,0);cancelLoco(l.id);l.speed=0;l.dir=0;hold[l.id]=0;fnStopOff(l);if(view==='main')updLoco(l);});
  $('#estop').classList.add('on');
  api('/api/estop',{},{crit:'NOTHALT'});
}
document.addEventListener('keydown',e=>{if(e.key==='Escape'&&view!=='setup'&&!anyDialogOpen())estop();});

/* ---------- Lok-Info ---------- */
const LP=[['fwd','Vorwärts'],['bwd','Rückwärts'],['ena','Geschwindigkeit (PWM)'],['light','Licht'],['led','Status-LED']];
function locoInfo(id){
  const l=loco(id);if(!l)return;
  const st=devStatus(l),canUpd=S.slavefw&&l.fw!==S.slavefw&&l.online;
  openDlg('Lok: '+l.name,`
    <label for="iName">Name</label>
    <div class="row"><input type="text" id="iName" maxlength="24" value="${esc(l.name)}"><button class="btn pri" onclick="saveName('loco',${id})">Speichern</button></div>
    <div class="kv"><b>Status</b><span>${st.text}</span><b>Nummer</b><span>${id}</span><b>MAC</b><span class="mac">${esc(l.mac)}</span>
      <b>Firmware</b><span>${esc(l.fw||'?')}${S.slavefw&&newer(S.slavefw,l.fw)?' → '+esc(S.slavefw)+' verfügbar':''}</span></div>
    <hr><b>Fahrverhalten</b>
    <div class="kv nxp"><b>Anfahren</b><span>${fmtS(l.acc)}</span><b>Bremsen</b><span>${fmtS(l.brk)}</span><b>PWM-Frequenz</b><span>${fmtHz(l.hz)}</span><b>Anfahrleistung</b><span>${l.vmin||0} %</span></div>
    <p class="mute nxp" style="margin:4px 0">Ändern im Expertenmodus (☰ → Einstellungen → Bedienung).</p>
    <div class="xp">
    <p class="mute" style="margin:4px 0">Zeit von 0 auf 100 % bzw. von 100 % bis zum Stillstand. „Stop“ bremst mit der Bremszeit, Nothalt hält immer sofort.</p>
    <label for="rAcc">Anfahren: <b id="rAccV">${fmtS(l.acc)}</b></label>
    <input type="range" id="rAcc" min="5" max="200" step="5" value="${l.acc||80}" oninput="$('#rAccV').textContent=fmtS(this.value)">
    <label for="rBrk">Bremsen: <b id="rBrkV">${fmtS(l.brk)}</b></label>
    <input type="range" id="rBrk" min="5" max="200" step="5" value="${l.brk||60}" oninput="$('#rBrkV').textContent=fmtS(this.value)">
    <label for="rVmin">Anfahrleistung: <b id="rVminV">${l.vmin||0} %</b></label>
    <input type="range" id="rVmin" min="0" max="60" step="1" value="${l.vmin||0}" oninput="$('#rVminV').textContent=this.value+' %'">
    <p class="mute" style="margin:2px 0 6px">Leistung, bei der die Lok gerade eben losfährt. Der Regler beginnt dann dort:
      1 % = Anfahrleistung, 100 % = volle Leistung. So: Lok aufbocken, Anfahrleistung auf 0, Regler langsam
      hochschieben, bis die Räder drehen – diesen Wert minus 1–2 % hier eintragen.</p>
    <label for="rHz">PWM-Frequenz des Motors (30–20000 Hz)</label>
    <div class="row"><input type="number" id="rHz" min="30" max="20000" step="1" inputmode="numeric" value="${l.hz||15000}" list="hzList" style="flex:1"><span class="mute">Hz</span></div>
    <datalist id="hzList">${[100,200,300,500,1000,2000,5000,10000,15000,20000].map(v=>`<option value="${v}">`).join('')}</datalist>
    <div class="row wrap" style="margin-top:6px">${[[100,'100 Hz'],[300,'300 Hz'],[1000,'1 kHz'],[15000,'15 kHz'],[20000,'20 kHz']].map(v=>`<button type="button" class="btn" onclick="$('#rHz').value=${v[0]}">${v[1]}</button>`).join('')}</div>
    <div class="warnbox" style="margin-top:8px">⚠ <b>PWM-Frequenz:</b> Niedrig (≈ 100–300 Hz) gibt alten Glockenanker-/LGB-Motoren
      mehr Kraft beim Anfahren, brummt aber hörbar. Hoch (≈ 15–20 kHz) ist unhörbar, manche Motoren laufen damit
      aber erst später an. Der Motortreiber muss die Frequenz können (L298N: bis ca. 20 kHz).
      Probiere bei aufgebockter Lok und beobachte die Motortemperatur. Wirkt sofort, ohne Neustart.</div>
    <div class="row" style="margin-top:8px"><button class="btn pri" onclick="saveRamp(${id})">Fahrverhalten speichern</button>
      <button class="btn" onclick="$('#rAcc').value=80;$('#rBrk').value=60;$('#rHz').value=15000;$('#rVmin').value=0;$('#rAccV').textContent=fmtS(80);$('#rBrkV').textContent=fmtS(60);$('#rVminV').textContent='0 %'">Standard</button></div>
    <div id="rMsg"></div>
    </div>
    <hr><b>Pinbelegung</b>
    <div class="kv">${LP.map((p,k)=>`<b>${p[1]}</b><span>${pl(l.pins[k])}</span>`).join('')}</div>
    <button class="btn xp" id="pinEditBtn" onclick="$('#pinEdit').hidden=false;this.hidden=true">Pins ändern …</button>
    <div id="pinEdit" class="xp" hidden>
      <div class="warnbox">⚠ <b>Achtung:</b> Falsche Pins können den Motortreiber oder angeschlossene Bauteile beschädigen
      oder die Lok unkontrolliert fahren lassen. Nur ändern, wenn die Lok wirklich so verdrahtet ist.
      Die Lok startet danach neu.</div>
      <div class="pgrid">${LP.map((p,k)=>`<label for="pin_${p[0]}">${p[1]}</label><select id="pin_${p[0]}">${pinOptions(S.safe.filter(x=>!(l.fn||[]).some(f=>f.p===x)),l.pins[k])}</select>`).join('')}</div>
      <div class="row" style="margin-top:10px"><button class="btn pri" onclick="savePins(${id})"${l.online?'':' disabled'}>Pins speichern</button>
      <button class="btn" onclick="locoInfo(${id})">Abbrechen</button></div>
    </div>
    <hr><div class="row"><b style="flex:1">Zusatzfunktionen</b><span class="mute">${(l.fn||[]).length} / 8</span></div>
    <p class="mute" style="margin:4px 0">z. B. Fahrstandlicht, Rauch, Innenbeleuchtung – jede Funktion schaltet einen freien Pin der Lok ein und aus.
      ${l.online&&!l.fnSynced?' <b>Wird gerade an die Lok übertragen …</b>':''}</p>
    ${(l.fn||[]).map((f,k)=>`<div class="lrow"><span>${esc(f.n)}</span><span class="mac">${pl(f.p)}</span>
      ${f.o?'<span class="pill">aus bei Nothalt</span>':''}<button class="btn" onclick="fnEdit(${id},${k})">Bearbeiten</button></div>`).join('')}
    ${(l.fn||[]).length<8?`<button class="btn" style="margin-top:6px" onclick="fnEdit(${id},-1)">+ Funktion</button>`:''}
    <div id="fnForm"></div>
    <div id="iMsg"></div>
    <hr><div class="row wrap">
      <button class="btn" onclick="ident({kind:'loco',id:${id}})">Blinken</button>
      ${canUpd?`<button class="btn" onclick="startDevUpdate({kind:'loco',id:${id}})">Firmware aktualisieren</button>`:''}
      <button class="btn red" onclick="forget('loco',${id})">Entfernen</button></div>`);
}
const fmtS=ds=>((+ds||0)/10).toLocaleString('de-DE',{minimumFractionDigits:1,maximumFractionDigits:1})+' s';
const fmtHz=hz=>(+hz||0)>=1000?((+hz)/1000).toLocaleString('de-DE',{maximumFractionDigits:2})+' kHz':(+hz||0)+' Hz';
async function saveRamp(id){
  const hz=+$('#rHz').value;
  if(!(hz>=30&&hz<=20000)){msg('#rMsg','PWM-Frequenz: 30–20000 Hz.','err');return;}
  const r=await api('/api/loco',{id,acc:$('#rAcc').value,brk:$('#rBrk').value,hz:Math.round(hz),vmin:$('#rVmin').value});
  msg('#rMsg',r.ok?'Gespeichert – gilt sofort.':(r.error||'Fehler'),r.ok?'ok':'err');
}
async function saveName(kind,id){
  const n=$('#iName').value.trim();if(!n)return;
  const r=await api('/api/rename',{kind,id,name:n});
  msg('#iMsg',r.ok?'Gespeichert.':(r.error||'Fehler'),r.ok?'ok':'err');
}
/* ---------- Zusatzfunktionen ---------- */
const FN_NAMES=['Fahrstandlicht','Fahrstand 1','Fahrstand 2','Rauch','Innenbeleuchtung','Rücklicht','Führerstand','Sound','Kupplung'];
const fnFree=(l,ignore)=>S.safe.filter(p=>!l.pins.includes(p)&&!(l.fn||[]).some((f,k)=>k!==ignore&&f.p===p));
function fnEdit(id,k){
  const l=loco(id);if(!l)return;
  const f=k>=0?l.fn[k]:{n:'',p:-1,o:false},free=fnFree(l,k);
  if(!free.length){msg('#iMsg','Keine freien Pins mehr an dieser Lok.','err');return;}
  $('#fnForm').innerHTML=`<div class="card" style="margin-top:10px">
    <b>${k>=0?'Funktion bearbeiten':'Neue Funktion'}</b>
    <div class="warnbox">⚠ <b>Achtung:</b> Der Pin muss wirklich mit diesem Verbraucher (bzw. seinem Transistor/Relais) verbunden sein.
    Ein ESP32-Pin liefert nur wenige mA – Lampen, Rauch­erzeuger usw. immer über einen Treiber anschließen.</div>
    <label>Name</label>
    <div class="fnchips">${FN_NAMES.map(n=>`<button type="button" class="chip${n===f.n?' on':''}" data-fn="${esc(n)}" onclick="fnPick(this)">${esc(n)}</button>`).join('')}
      <button type="button" class="chip${f.n&&!FN_NAMES.includes(f.n)?' on':''}" id="fnOwn" onclick="fnPick(this)" title="Eigenen Namen vergeben">＋ Eigener Name</button></div>
    <input type="text" id="fnName" maxlength="19" value="${esc(f.n)}" placeholder="Eigener Name, z. B. Dampfpfeife"${f.n&&!FN_NAMES.includes(f.n)?'':' hidden'}>
    <label for="fnPin">Pin (nur freie, sichere Pins)</label>
    <select id="fnPin">${pinOptions(free,f.p)}</select>
    <label style="display:flex;gap:8px;align-items:center;font-weight:400"><input type="checkbox" id="fnOff"${f.o?' checked':''}>
      Bei Nothalt und Verbindungsverlust ausschalten <span class="mute">(empfohlen für Rauch)</span></label>
    <div class="row wrap" style="margin-top:10px"><button class="btn pri" onclick="fnSave(${id},${k})">Speichern</button>
    ${k>=0?`<button class="btn red" onclick="fnDel(${id},${k})">Löschen</button>`:''}
    <button class="btn" onclick="$('#fnForm').innerHTML=''">Abbrechen</button></div></div>`;
  if(!$('#fnName').hidden)$('#fnName').focus();
}
// Namensvorschlag antippen oder „＋ Eigener Name“ für ein freies Textfeld
function fnPick(b){
  $$('.fnchips .chip').forEach(c=>c.classList.toggle('on',c===b));
  const inp=$('#fnName');
  if(b.id==='fnOwn'){inp.hidden=false;if(FN_NAMES.includes(inp.value))inp.value='';inp.focus();}
  else{inp.hidden=true;inp.value=b.dataset.fn;}
}
async function fnSave(id,k){
  const a={id,name:$('#fnName').value.trim(),pin:$('#fnPin').value,off:$('#fnOff').checked?1:0};
  if(!a.name){msg('#iMsg','Bitte einen Namen eingeben.','err');return;}
  if(k>=0)a.idx=k;
  const r=await api(k>=0?'/api/fn/edit':'/api/fn/add',a);
  if(r.ok)locoInfo(id);else msg('#iMsg',r.error||'Fehler','err');
}
async function fnDel(id,k){
  const l=loco(id);
  if(!confirm('Funktion „'+(l&&l.fn[k]?l.fn[k].n:'')+'“ löschen?'))return;
  const r=await api('/api/fn/del',{id,idx:k});
  if(r.ok)locoInfo(id);else msg('#iMsg',r.error||'Fehler','err');
}
function toggleFn(id,k){
  const l=loco(id),f=l&&l.fn[k];if(!f)return;
  const v=!f.on;setPending('f'+id+'_'+k,v);f.on=v;updLoco(l);
  api('/api/loco',{id,fn:k,on:v?1:0},{key:'f'+id+'_'+k});
}

async function savePins(id){
  const a={id},seen=new Set();
  for(const [k] of LP){const v=+$('#pin_'+k).value;if(seen.has(v)){msg('#iMsg','Jeder Pin darf nur einmal vorkommen.','err');return;}seen.add(v);a[k]=v;}
  if(!confirm('Neue Pinbelegung wirklich speichern? Die Lok startet neu.'))return;
  const r=await api('/api/pins',a);
  msg('#iMsg',r.ok?'Gesendet – die Lok startet neu und meldet dann die neuen Pins.':(r.error||'Fehler'),r.ok?'ok':'err');
}

/* ---------- Geräte hinzufügen ---------- */
function openAddMenu(){
  openDlg('Hinzufügen',`
    <div class="addmenu">
      <button class="btn big" onclick="openPair('loco')">🚂 <b>Lok</b><small>Neue Lok-Platine koppeln</small></button>
      <button class="btn big" onclick="openAddSwitch()">🔀 <b>Weiche</b><small>An der Zentrale oder an einem Weichenmodul</small></button>
      <button class="btn big" onclick="openPair('switch')">📦 <b>Weichenmodul</b><small>Weitere Platine für mehr Weichen koppeln</small></button>
    </div>`);
}
function openPair(role){pairRole=role||'loco';$('#newlist').dataset.key='-';if($('#dlg').open)$('#dlg').close();$('#pairdlg').showModal();renderNew();}
function closePair(){$('#pairdlg').close();}
function renderNew(){
  if(!$('#pairdlg').open)return;
  const box=$('#newlist'),list=S.new||[],key=list.map(n=>n.mac).join(',');
  if(box.dataset.key===key)return;
  const typed={},roles={},pinSel={};
  box.querySelectorAll('input[data-mac]').forEach(i=>typed[i.dataset.mac]=i.value);
  box.querySelectorAll('select[data-mac]').forEach(i=>roles[i.dataset.mac]=i.value);
  box.querySelectorAll('select[data-pmac]').forEach(i=>pinSel[i.dataset.pmac+'|'+i.dataset.pk]=+i.value);
  box.dataset.key=key;
  if(!list.length){
    box.innerHTML='<div class="searching"><span class="spin"></span>Suche nach neuen Geräten…</div>';
    return;
  }
  box.innerHTML=list.map(n=>`<div class="newrow">
    <div class="row"><b style="flex:1">${n.was?'Wieder koppeln: '+esc(n.was):'Neues Gerät'}</b><span class="mac">${esc(n.mac)}</span></div>
    ${n.was?'<div class="mute">Dieses Gerät war schon gekoppelt, hat seine Kopplung aber verloren (z. B. nach einem Schlüsselwechsel).</div>':''}
    <select data-mac="${esc(n.mac)}" onchange="pairRoleChg(this)"><option value="loco">🚂 Als Lok</option><option value="switch">🔀 Als Weichenmodul</option></select>
    <input type="text" data-mac="${esc(n.mac)}" maxlength="24" placeholder="Name, z. B. V100 rot oder Bahnhof">
    <div class="pairpins" data-for="${esc(n.mac)}">
      <b>Pinbelegung der Lok</b>
      <p class="mute" style="margin:2px 0 6px">Vorausgewählt ist die Standardbelegung. Nur ändern, wenn die Lok anders verdrahtet ist
        – falsche Pins können Motortreiber oder Bauteile beschädigen. Später jederzeit unter ⓘ → Pins änderbar.</p>
      <div class="pgrid">${LP.map((p,k)=>`<label>${p[1]}</label><select data-pmac="${esc(n.mac)}" data-pk="${k}">${pinOptions(S.safe,pairPinDefault(n,k))}</select>`).join('')}</div>
      <button type="button" class="btn" style="margin-top:6px" onclick="pairPinsStd('${esc(n.mac)}')">Standardbelegung</button>
    </div>
    <div class="row"><button class="btn" onclick="ident({mac:'${esc(n.mac)}'})">Blinken</button>
    <button class="btn pri" onclick="pair('${esc(n.mac)}')">Hinzufügen</button></div></div>`).join('');
  box.querySelectorAll('input[data-mac]').forEach(i=>{if(typed[i.dataset.mac])i.value=typed[i.dataset.mac];});
  box.querySelectorAll('select[data-mac]').forEach(i=>{const n=list.find(x=>x.mac===i.dataset.mac);i.value=roles[i.dataset.mac]||(n&&n.wasRole)||pairRole;pairRoleChg(i);});
  box.querySelectorAll('select[data-pmac]').forEach(i=>{const v=pinSel[i.dataset.pmac+'|'+i.dataset.pk];if(v!==undefined)i.value=v;});
  box.querySelectorAll('input[data-mac]').forEach(i=>{const n=list.find(x=>x.mac===i.dataset.mac);if(!i.value&&n&&n.was)i.value=n.was;});
}
// Pins beim Hinzufügen: gekoppelt gewesene Lok behält ihre bekannten Pins, sonst Standardbelegung
const DEF_PINS=()=>S.dpins||[22,21,17,16,18];
function pairPinDefault(n,k){const l=S.locos.find(x=>x.mac===n.mac);return (l&&l.pins&&l.pins.length===LP.length?l.pins:DEF_PINS())[k];}
function pairRoleChg(sel){const b=$('#newlist .pairpins[data-for="'+sel.dataset.mac+'"]');if(b)b.hidden=sel.value!=='loco';}
function pairPinsStd(mac){$$('#newlist select[data-pmac="'+mac+'"]').forEach(s=>{s.value=DEF_PINS()[+s.dataset.pk];});}
async function pair(mac){
  const inp=$('#newlist input[data-mac="'+mac+'"]'),sel=$('#newlist select[data-mac="'+mac+'"]');
  const a={mac,role:sel.value,name:inp?inp.value.trim():''};
  if(sel.value==='loco'){
    const seen=new Set();
    for(const s of $$('#newlist select[data-pmac="'+mac+'"]')){
      const v=+s.value;if(seen.has(v)){alert('Jeder Pin darf nur einmal vorkommen.');return;}seen.add(v);a[LP[+s.dataset.pk][0]]=v;
    }
  }
  const r=await api('/api/pair',a);
  if(r&&r.ok)closePair();else alert('Hinzufügen fehlgeschlagen: '+((r&&r.error)||'unbekannter Fehler'));
}
function ident(a){api('/api/identify',a);}
function forget(kind,id){
  const d=kind==='mod'?mod(id):loco(id),n=d?d.name:'Gerät';
  let extra='';
  if(kind==='mod'){const c=S.switches.filter(s=>s.src===id).length;if(c)extra=`\n\nAchtung: Die ${c} Weiche(n) an diesem Modul werden ebenfalls entfernt.`;}
  if(confirm('„'+n+'“ entfernen?\n\nDas Gerät wechselt in den Kopplungsmodus und kann danach neu hinzugefügt werden.'+extra))
    api('/api/forget',{kind,id}).then(r=>{if(r.ok)closeDlg();else alert(r.error||'Fehler');});
}

/* ---------- Weichen ---------- */
// Weichen: gruppiert nach Zentrale und Weichenmodulen, je Weiche ein Schalter Links/Rechts
const swTpl=s=>`<div class="card sw" id="s${s.id}">
  <div class="row"><span class="name"></span><button class="ib" onclick="switchInfo(${s.id})" title="Info &amp; Bearbeiten">i</button></div>
  <div class="mac where"></div>
  <button class="tog" role="switch" aria-checked="false" onclick="swToggle(${s.id})">
    <span class="knob"></span><span class="lbl l0"><span class="ar">◀</span> Links</span><span class="lbl l1">Rechts <span class="ar">▶</span></span></button>
</div>`;
function renderSwitches(){
  const box=$('#switches'),srcs=[0,...S.modules.map(m=>m.id)];
  const key=srcs.join(',')+'|'+S.switches.map(s=>s.id+':'+s.src).join(',');
  if(box.dataset.key!==key){
    box.dataset.key=key;
    const multi=S.modules.length>0;
    let h='';
    srcs.forEach(src=>{
      const list=S.switches.filter(s=>s.src===src);
      if(multi)h+=src===0?`<div class="grp"><b>🖥 Zentrale</b><span class="mute">${list.length} Weichen</span>
          <button class="ib" onclick="openAddSwitch(0)" title="Weiche an der Zentrale hinzufügen">+</button></div>`
        :`<div class="grp mod" id="g${src}"><b></b><span class="pill gst"></span><span class="mute">${list.length} Weichen</span>
          <button class="ib" onclick="openAddSwitch(${src})" title="Weiche an diesem Modul hinzufügen">+</button>
          <button class="ib" onclick="modInfo(${src})" title="Modul: Info, Umbenennen, Entfernen">i</button></div>`;
      if(list.length)h+=`<div class="grid sm">${list.map(swTpl).join('')}</div>`;
      else if(multi)h+=`<div class="empty">${src===0?'Keine Weiche an der Zentrale.':'Noch keine Weiche an diesem Modul – mit „+ Weiche“ anlegen.'}</div>`;
    });
    box.innerHTML=h||'<div class="empty">Noch keine Weiche. Mit „+ Weiche“ anlegen.</div>';
  }
  S.modules.forEach(m=>{
    const g=$('#g'+m.id);if(!g)return;
    $('b',g).textContent='🔀 '+m.name;
    const st=devStatus(m),p=$('.gst',g);p.textContent=st.text;p.className='pill gst'+st.cls;
  });
  S.switches.forEach(updSwitch);
}
function updSwitch(s){
  const c=$('#s'+s.id);if(!c)return;
  $('.name',c).textContent=s.name;
  const m=s.src?mod(s.src):null,off=m&&!m.online;
  if(!s.fail)s.pos=pending('s'+s.id,s.pos);else delete pend['s'+s.id];
  $('.where',c).textContent=pl(s.pin)+(off?' · Modul offline':'')+(s.fail?' · nicht geschaltet!':'');
  c.classList.toggle('busy',!!s.busy);c.classList.toggle('fail',!!s.fail);c.classList.toggle('off',!!off);
  const t=$('.tog',c);t.setAttribute('aria-checked',s.pos===1);
  $('.l0',t).classList.toggle('on',s.pos===0);$('.l1',t).classList.toggle('on',s.pos===1);
  t.title='Steht auf '+(s.pos?'Rechts':'Links')+' – antippen zum Umschalten';
}
function sw(id,p){
  setPending('s'+id,p);
  const s=S.switches.find(x=>x.id===id);
  if(s){s.pos=p;s.busy=true;s.fail=false;updSwitch(s);}
  api('/api/switch',{id,pos:p},{key:'w'+id});
}
function swToggle(id){const s=S.switches.find(x=>x.id===id);if(s)sw(id,s.pos?0:1);}
function switchInfo(id){
  const s=S.switches.find(x=>x.id===id);if(!s)return;
  const polPin=s.src===0?S.zpol:(mod(s.src)||{}).pol;
  openDlg('Weiche: '+s.name,`
    <label for="iName">Name</label>
    <div class="row"><input type="text" id="iName" maxlength="24" value="${esc(s.name)}"><button class="btn pri" onclick="saveSwName(${id})">Speichern</button></div>
    <div class="kv"><b>Angeschlossen an</b><span>${esc(srcName(s.src))}</span><b>Spulen-Pin</b><span>${pl(s.pin)}</span>
      <b>Umschaltrelais</b><span>${pl(polPin)} (gemeinsam für alle Weichen an ${esc(srcName(s.src))})</span><b>Stellung</b><span>${s.pos?'Rechts':'Links'}</span></div>
    <button class="btn xp" onclick="$('#pinEdit').hidden=false;this.hidden=true">Pin ändern …</button>
    <div id="pinEdit" class="xp" hidden>
      <div class="warnbox">⚠ <b>Achtung:</b> Der neue Pin muss mit dem Relais dieser Weiche verbunden sein.
      Ein falscher Pin kann ein anderes Gerät schalten oder eine Weiche unerwartet umstellen.</div>
      <label for="iPin">Neuer Spulen-Pin (nur freie, sichere Pins)</label>
      <select id="iPin">${pinOptions(freePins(s.src,id),s.pin)}</select>
      <div class="row" style="margin-top:10px"><button class="btn pri" onclick="saveSwPin(${id})">Pin speichern</button>
      <button class="btn" onclick="switchInfo(${id})">Abbrechen</button></div>
    </div>
    <div id="iMsg"></div>
    <hr><div class="row wrap"><button class="btn red" onclick="delSwitch(${id})">Weiche entfernen</button></div>`);
}
async function saveSwName(id){const n=$('#iName').value.trim();if(!n)return;const r=await api('/api/sw/edit',{id,name:n});msg('#iMsg',r.ok?'Gespeichert.':(r.error||'Fehler'),r.ok?'ok':'err');}
async function saveSwPin(id){
  if(!confirm('Pin der Weiche wirklich ändern?'))return;
  const r=await api('/api/sw/edit',{id,pin:$('#iPin').value});
  if(r.ok)switchInfo(id);msg('#iMsg',r.ok?'Pin geändert.':(r.error||'Fehler'),r.ok?'ok':'err');
}
async function delSwitch(id){
  const s=S.switches.find(x=>x.id===id);
  if(!confirm('Weiche „'+(s?s.name:id)+'“ entfernen? Ihr Pin wird wieder frei.'))return;
  const r=await api('/api/sw/del',{id});if(r.ok)closeDlg();else msg('#iMsg',r.error||'Fehler','err');
}

/* ---------- + Weiche ---------- */
// pre = vorausgewählter Anschlussort (0 = Zentrale, 1..4 = Modul), z. B. vom "+" einer Gruppe
function openAddSwitch(pre){
  const srcs=[0,...S.modules.map(m=>m.id)];
  const opts=srcs.map(src=>{const n=freePins(src).length,m=src?mod(src):null;
    return {src,n,label:srcName(src)+' – '+n+' Pin'+(n===1?'':'s')+' frei'+(m&&!m.online?' (offline)':'')};});
  const wanted=pre===undefined?null:opts.find(o=>o.src===pre);
  if(wanted&&!wanted.n){
    openDlg('Keine freien Pins',`<p>An <b>${esc(srcName(pre))}</b> sind alle sicheren Pins belegt.</p>
      <div class="row wrap"><button class="btn pri" onclick="openAddSwitch()">Andere Einheit wählen</button>
      <button class="btn" onclick="openPair('switch')">Weichenmodul hinzufügen</button></div>`);
    return;
  }
  const best=wanted||opts.find(o=>o.n>0);
  if(!best){
    openDlg('Keine freien Pins mehr',`
      <p>Alle sicheren Pins ${S.modules.length?'der Zentrale und der Weichenmodule':'der Zentrale'} sind belegt.</p>
      <div class="warnbox">💡 Für weitere Weichen kannst du ein <b>Weichenmodul</b> hinzufügen: einen weiteren
      WEMOS D1 Mini ESP32 mit dem Slave-Sketch. Er wird per WLAN-Funk mit der Zentrale verbunden und kann bis zu 14 weitere
      Weichen schalten – gut auch für Weichen, die weit von der Zentrale entfernt liegen.</div>
      <div class="row wrap"><button class="btn pri" onclick="openPair('switch')">Weichenmodul hinzufügen</button>
      <button class="btn" onclick="closeDlg()">Schließen</button></div>`);
    return;
  }
  const zFull=opts[0].n===0;
  openDlg('Weiche hinzufügen',`
    ${zFull?`<div class="warnbox">Alle sicheren Pins der Zentrale sind belegt – die Weiche kommt an ein Weichenmodul.</div>`:''}
    <label for="aName">Name</label><input type="text" id="aName" maxlength="24" placeholder="z. B. Bahnhof Einfahrt">
    <label for="aSrc">Angeschlossen an</label>
    <select id="aSrc" onchange="fillAddPins()">${opts.map(o=>`<option value="${o.src}"${o.n?'':' disabled'}${o===best?' selected':''}>${esc(o.label)}</option>`).join('')}</select>
    <label for="aPin">Spulen-Pin</label><select id="aPin"></select>
    <p class="mute" id="aPol"></p>
    <div class="row wrap" style="margin-top:6px"><button class="btn pri" onclick="addSwitch()">Hinzufügen</button>
    <button class="btn" onclick="openPair('switch')">Weichenmodul hinzufügen …</button></div>
    <div id="iMsg"></div>`);
  fillAddPins();
}
function fillAddPins(){
  const src=+$('#aSrc').value;
  $('#aPin').innerHTML=pinOptions(freePins(src),-1);
  $('#aPol').textContent='Umschaltrelais für rechts: '+pl(src===0?S.zpol:(mod(src)||{}).pol)+' (gemeinsam für alle Weichen an '+srcName(src)+').';
}
async function addSwitch(){
  const src=+$('#aSrc').value,pin=+$('#aPin').value;
  const r=await api('/api/sw/add',{name:$('#aName').value.trim(),src,pin});
  if(!r.ok){msg('#iMsg',r.error||'Fehler','err');return;}
  closeDlg();
  // neue Weiche in ihrer Gruppe zeigen und kurz hervorheben
  const s=S.switches.find(x=>x.src===src&&x.pin===pin),c=s&&$('#s'+s.id);
  if(c){c.scrollIntoView({behavior:'smooth',block:'center'});c.classList.add('new');setTimeout(()=>c.classList.remove('new'),2500);}
}

/* ---------- Umschaltrelais / Module ---------- */
function editPolarity(src){
  const cur=src===0?S.zpol:(mod(src)||{}).pol;
  openDlg('Umschaltrelais: '+srcName(src),`
    <div class="kv"><b>Aktueller Pin</b><span>${pl(cur)}</span></div>
    <div class="warnbox">⚠ <b>Achtung:</b> Das Umschaltrelais polt die Spannung für „rechts“ um und wird von allen Weichen an
    ${esc(srcName(src))} gemeinsam genutzt. Ein falscher Pin lässt Weichen in die falsche Richtung schalten.</div>
    <label for="iPol">Neuer Pin</label><select id="iPol">${pinOptions([cur,...freePins(src)].sort((a,b)=>a-b),cur)}</select>
    <div class="row" style="margin-top:10px"><button class="btn pri" onclick="savePolarity(${src})">Speichern</button></div>
    <div id="iMsg"></div>`);
}
async function savePolarity(src){
  if(!confirm('Umschaltrelais-Pin wirklich ändern?'))return;
  const r=await api('/api/polarity',{src,pin:$('#iPol').value});
  msg('#iMsg',r.ok?'Gespeichert.':(r.error||'Fehler'),r.ok?'ok':'err');
}
function modInfo(id){
  const m=mod(id);if(!m)return;
  const st=devStatus(m),list=S.switches.filter(s=>s.src===id),canUpd=S.slavefw&&m.fw!==S.slavefw&&m.online;
  openDlg('Weichenmodul: '+m.name,`
    <label for="iName">Name</label>
    <div class="row"><input type="text" id="iName" maxlength="24" value="${esc(m.name)}"><button class="btn pri" onclick="saveName('mod',${id})">Speichern</button></div>
    <div class="kv"><b>Status</b><span>${st.text}${m.online&&!m.synced?' (Konfiguration wird übertragen…)':''}</span><b>MAC</b><span class="mac">${esc(m.mac)}</span>
      <b>Firmware</b><span>${esc(m.fw||'?')}</span><b>Status-LED</b><span>${pl(m.led)}</span>
      <b>Umschaltrelais</b><span>${pl(m.pol)}</span><b>Freie Pins</b><span>${freePins(id).length}</span></div>
    <b>Weichen an diesem Modul</b>
    <div class="mute">${list.length?list.map(s=>esc(s.name)+' – '+pl(s.pin)).join('<br>'):'noch keine'}</div>
    <div id="iMsg"></div>
    <hr><div class="row wrap">
      <button class="btn" onclick="ident({kind:'mod',id:${id}})">Blinken</button>
      <button class="btn xp" onclick="editPolarity(${id})">Umschaltrelais-Pin …</button>
      ${canUpd?`<button class="btn" onclick="startDevUpdate({kind:'mod',id:${id}})">Firmware aktualisieren</button>`:''}
      <button class="btn red" onclick="forget('mod',${id})">Entfernen</button></div>`);
}

/* ---------- Heimnetz-Auswahl ---------- */
let pick={ssid:'',ch:0,lock:true};
function initPicker(sel){
  pick={ssid:'',ch:0,lock:true};
  $(sel).innerHTML=`<div class="row"><button class="btn" type="button" onclick="scan('${sel}')">🔍 Netzwerke suchen</button></div>
    <div class="nets"></div>
    <div class="pp" hidden><label>Passwort für <span class="pn"></span></label>
    <div class="pw"><input type="password" class="hp" maxlength="63" autocomplete="off"><button type="button" onclick="pwToggle(this)">zeigen</button></div></div>`;
  scan(sel);
}
async function scan(sel){
  const box=$(sel+' .nets');
  box.innerHTML='<div class="searching"><span class="spin"></span>Suche Netzwerke … (dauert ein paar Sekunden)</div>';
  for(let i=0;i<20;i++){
    try{
      const r=await (await fetch('/api/scan',{cache:'no-store'})).json();
      if(!r.scanning){
        const nets=(r.nets||[]).sort((a,b)=>b.rssi-a.rssi);
        box.innerHTML=nets.length?nets.map((n,k)=>`<button type="button" class="net" data-k="${k}"><span>${esc(n.ssid)}</span><b class="sig">${n.lock?'🔒 ':''}${bars(n.rssi)}</b></button>`).join('')
          :'<div class="mute">Keine Netzwerke gefunden.</div>';
        box.querySelectorAll('.net').forEach(b=>b.onclick=()=>{
          const n=nets[+b.dataset.k];pick={ssid:n.ssid,ch:n.ch,lock:n.lock};
          box.querySelectorAll('.net').forEach(x=>x.classList.toggle('on',x===b));
          $(sel+' .pp').hidden=!n.lock;$(sel+' .pn').textContent=n.ssid;$(sel+' .hp').value='';
          if(n.lock)$(sel+' .hp').focus();
        });
        return;
      }
    }catch(e){}
    await new Promise(r=>setTimeout(r,1000));
  }
  box.innerHTML='<div class="mute">Suche fehlgeschlagen – bitte erneut versuchen.</div>';
}
const bars=r=>r>-55?'▂▄▆█':r>-67?'▂▄▆':r>-78?'▂▄':'▂';

/* Live-Hinweis beim Passwort und Enter = Speichern (Handy-Tastatur „Fertig“) */
function setupPwHint(){
  const p1=$('#sApPass').value,p2=$('#sApPass2').value,h=$('#sPwHint');
  h.textContent=!p1&&!p2?'':p1.length<8?'Noch '+(8-p1.length)+' Zeichen bis zum Minimum':!p2?'':p1===p2?'✓ Passwörter stimmen überein':'✗ Passwörter stimmen nicht überein';
  h.style.color=p1.length>=8&&p1===p2?'var(--ok)':'';
}
['#sApPass','#sApPass2'].forEach(s=>{const e=$(s);e.addEventListener('input',setupPwHint);
  e.addEventListener('keydown',ev=>{if(ev.key==='Enter'){ev.preventDefault();e.blur();saveSetup();}});});
function setupMsg(t,c){msg('#sMsg',t,c);const e=$('#sMsg');if(e&&e.scrollIntoView)e.scrollIntoView({block:'center',behavior:'smooth'});}
let setupBusy=false;
async function saveSetup(){
  if(setupBusy)return;
  if(document.activeElement&&document.activeElement.blur)document.activeElement.blur();
  const a={apSsid:$('#sApSsid').value.trim(),apPass:$('#sApPass').value,apPass2:$('#sApPass2').value,homeMode:pick.ssid?'set':'none'};
  if(!a.apSsid){setupMsg('Bitte einen Namen für das Gartenbahn-WLAN eingeben.','err');return;}
  if(a.apPass.length<8){setupMsg('Das Passwort braucht mindestens 8 Zeichen.','err');return;}
  if(a.apPass!==a.apPass2){setupMsg('Die beiden Passwort-Eingaben stimmen nicht überein.','err');return;}
  if(pick.ssid){a.homeSsid=pick.ssid;a.homeCh=pick.ch;a.homePass=$('#sPick .hp').value;}
  setupBusy=true;const b=$('#sSave');b.disabled=true;b.textContent='Speichere …';
  setupMsg('Speichere …');
  let r;
  try{
    const ac=window.AbortController?new AbortController():null;
    const to=setTimeout(()=>ac&&ac.abort(),12000);
    const resp=await fetch('/api/wifi',{method:'POST',body:new URLSearchParams(a),signal:ac?ac.signal:undefined});
    clearTimeout(to);
    r=await resp.json().catch(()=>({ok:resp.ok}));
  }catch(e){r={ok:false,error:'Keine Antwort von der Zentrale – bitte noch einmal tippen.'};}
  setupBusy=false;b.disabled=false;b.textContent='Speichern und starten';
  if(!r.ok){setupMsg(r.error||'Fehler','err');return;}
  const home=pick.ssid?`\n\nIm Heimnetz „${pick.ssid}“ erreichst du sie unter http://gartenbahn.local`:'';
  $('#vSetup').innerHTML=`<div class="card"><h3>Fertig! ✅</h3><p style="white-space:pre-line">Die Zentrale startet neu.\n\nVerbinde dein Handy jetzt mit dem WLAN „${esc(a.apSsid)}“ und öffne\nhttp://192.168.4.1${esc(home)}</p></div>`;
}

/* ---------- Einstellungen ---------- */
function renderSettings(){
  const n=S.net||{};
  $('#hwLed').textContent=pl(S.zled)+' (fest)';$('#hwPol').textContent=pl(S.zpol);$('#hwFree').textContent=freePins(0).map(pl).join(', ')||'keine';
  const ml=$('#modList');
  ml.innerHTML=S.modules.length?S.modules.map(m=>{const st=devStatus(m);return `<div class="lrow"><span>${esc(m.name)}</span>
    <span class="pill${st.cls}">${st.text}</span><span class="mute">${S.switches.filter(s=>s.src===m.id).length} Weichen</span>
    <button class="ib" onclick="modInfo(${m.id})">i</button></div>`;}).join(''):'<div class="mute">Noch kein Weichenmodul.</div>';
  $('#nAp').textContent=n.ap||'';$('#nCh').textContent=n.ch||'';
  const k=S.key||{};$('#kId').textContent=k.id||'';$('#kMode').textContent=k.mode?'aus eigenem Funk-Passwort':'zufällig erzeugt';
  $('#nHome').textContent=!n.home?'nicht eingerichtet':n.homeState==='ok'?`verbunden mit „${n.home}“ – http://${n.homeIp} oder http://gartenbahn.local`
    :n.homeState==='connecting'?`verbinde mit „${n.home}“ …`:`„${n.home}“ nicht erreichbar (neuer Versuch jede Minute)`;
  $('#homeDel').hidden=!n.home;
  $('#fZ').textContent=S.fw||'';
  $('#fL').textContent=S.slavefw?S.slavefw+' gespeichert':'keine gespeichert';
  pkgRender();
  ghRender();
  const devs=[...S.locos.map(d=>({...d,kind:'loco',icon:'🚂'})),...S.modules.map(d=>({...d,kind:'mod',icon:'🔀'}))];
  const st=['','in Warteschlange','läuft …','fertig ✅','fehlgeschlagen ❌'];
  $('#lList').innerHTML=devs.length?devs.map(d=>{
    const need=S.slavefw&&d.fw!==S.slavefw,busy=d.upd===1||d.upd===2;
    return `<div class="lrow"><span>${d.icon} ${esc(d.name)}</span><span class="mac">${esc(d.fw||'?')}</span>
      <span class="mute">${!d.online?'offline':st[d.upd]||(need?(newer(S.slavefw,d.fw)?'Update verfügbar':'andere Version'):'aktuell')}</span>
      ${need&&d.online&&!busy?`<button class="btn" onclick="startDevUpdate({kind:'${d.kind}',id:${d.id}})">Aktualisieren</button>`:''}</div>`;}).join('')
    :'<div class="mute">Noch kein Gerät gekoppelt.</div>';
  $('#updAll').disabled=!S.slavefw||!devs.some(d=>d.online&&d.fw!==S.slavefw&&d.upd!==1&&d.upd!==2);
}
/* ---------- Darstellung (pro Gerät im Browser gespeichert) ---------- */
function getTheme(){try{const t=localStorage.getItem('gbTheme');return t==='light'||t==='dark'?t:'system';}catch(e){return 'system';}}
function setTheme(t){
  const r=document.documentElement;
  if(t==='light'||t==='dark')r.dataset.theme=t;else delete r.dataset.theme;
  try{localStorage.setItem('gbTheme',t);}catch(e){}
  updTheme();
}
/* ---------- Expertenmodus (pro Gerät im Browser gespeichert) ---------- */
function setExpert(on){
  document.documentElement.classList.toggle('expert',on);
  try{localStorage.setItem('gbExpert',on?'1':'0');}catch(e){}
  updTheme();
}
function updTheme(){
  const ex=document.documentElement.classList.contains('expert');
  document.querySelectorAll('#expSeg button').forEach(b=>b.classList.toggle('on',b.dataset.x===(ex?'1':'0')));
  const t=getTheme();
  document.querySelectorAll('#themeSeg button').forEach(b=>b.classList.toggle('on',b.dataset.t===t));
  const m=document.querySelector('meta[name=theme-color]');
  if(m)m.content=getComputedStyle(document.documentElement).getPropertyValue('--bg').trim();
}
updTheme();
try{matchMedia('(prefers-color-scheme: dark)').addEventListener('change',updTheme);}catch(e){}

/* ---------- Funk-Schlüssel ---------- */
function showRekey(){$('#rekeyBox').hidden=false;$('#kP1').value='';$('#kP2').value='';msg('#kMsg','');}
async function rekey(mode){
  const a={mode};
  if(mode==='pass'){
    a.pass1=$('#kP1').value;a.pass2=$('#kP2').value;
    if(a.pass1.length<12){msg('#kMsg','Das Funk-Passwort braucht mindestens 12 Zeichen.','err');return;}
    if(a.pass1!==a.pass2){msg('#kMsg','Die beiden Eingaben stimmen nicht überein.','err');return;}
  }
  if(!confirm('Funk-Schlüssel jetzt wechseln? Alle Loks halten kurz an.'))return;
  msg('#kMsg','Wechsle Schlüssel …');
  const r=await api('/api/rekey',a);
  if(!r.ok){msg('#kMsg',r.error||'Fehler','err');return;}
  $('#rekeyBox').hidden=true;
  msg('#kMsg','Neuer Funk-Schlüssel aktiv.'+(r.missing?' Nicht erreichbar und daher neu zu koppeln: '+r.missing+'.':' Alle Geräte wurden umgestellt.'),r.missing?'err':'ok');
}

/* ---------- Ereignisprotokoll ---------- */
const BAD=/verloren|nicht geschaltet|NOTHALT|falsch|fehlgeschlagen|nicht erreichbar|antwortet nicht|nicht lesbar/;
let logT=0;
async function loadLog(){
  clearTimeout(logT);
  if(view!=='log')return;
  try{
    const r=await (await fetch('/api/log',{cache:'no-store'})).json(),now=Date.now();
    const f=t=>{const d=new Date(now-(r.now-t));return d.toLocaleTimeString('de-DE',{hour:'2-digit',minute:'2-digit',second:'2-digit'});};
    $('#logList').innerHTML=r.ev.length?r.ev.map(e=>`<div class="logrow${BAD.test(e.m)?' bad':''}"><time>${f(e.t)}</time><span>${esc(e.m)}</span></div>`).join('')
      :'<div class="mute">Noch keine Ereignisse.</div>';
  }catch(e){}
  logT=setTimeout(loadLog,2000);
}

function showPick(){homeMode='set';$('#homeNote').textContent='';$('#ePick').hidden=false;initPicker('#ePick');}
async function saveNet(){
  const a={apSsid:$('#eApSsid').value.trim(),apPass:$('#eApPass').value,apPass2:$('#eApPass2').value,homeMode};
  if(a.apPass&&a.apPass.length<8){msg('#eMsg','Das Passwort braucht mindestens 8 Zeichen.','err');return;}
  if(a.apPass!==a.apPass2){msg('#eMsg','Die beiden Passwort-Eingaben stimmen nicht überein.','err');return;}
  if(homeMode==='set'){
    if(!pick.ssid){msg('#eMsg','Bitte ein Heimnetz auswählen.','err');return;}
    a.homeSsid=pick.ssid;a.homeCh=pick.ch;a.homePass=$('#ePick .hp').value;
  }
  if(!confirm('Netzwerk speichern? Die Zentrale startet neu, alle Loks halten kurz an.'))return;
  const r=await api('/api/wifi',a);
  if(!r.ok){msg('#eMsg',r.error||'Fehler','err');return;}
  wait('Gespeichert. Die Zentrale startet neu – ggf. Handy neu mit „'+a.apSsid+'“ verbinden.');
}
function startDevUpdate(a){api('/api/devupdate',a).then(r=>{if(!r.ok)alert(r.error||'Fehler');else if($('#dlg').open)closeDlg();});}
function factory(){
  if(!confirm('Wirklich auf Werkseinstellungen zurücksetzen?\n\nWLAN, Heimnetz, alle Geräte, Weichen und Namen werden gelöscht.'))return;
  if(!confirm('Sicher? Danach muss die Zentrale neu eingerichtet werden.'))return;
  api('/api/factory',{}).then(()=>wait('Zurückgesetzt. Mit dem WLAN „Gartenbahn-Setup“ verbinden und neu einrichten.'));
}
function wait(text){msg('#sysMsg',text,'ok');msg('#eMsg',text,'ok');setTimeout(()=>location.reload(),12000);}

/* ---------- Firmware-Upload ---------- */
function upload(url,fileSel,progSel,msgSel,done){
  const f=$(fileSel).files[0];
  if(!f){msg(msgSel,'Bitte zuerst eine .bin-Datei auswählen.','err');return;}
  if(!confirm('„'+f.name+'“ hochladen? Alle Loks halten an.'))return;
  const x=new XMLHttpRequest(),bar=$(progSel+' i');
  $(progSel).hidden=false;bar.style.width='0';msg(msgSel,'Lade hoch …');
  x.open('POST',url);
  x.upload.onprogress=e=>{if(e.lengthComputable)bar.style.width=(e.loaded/e.total*100)+'%';};
  x.onload=()=>{let r={};try{r=JSON.parse(x.responseText);}catch(e){}
    if(x.status===200&&r.ok){bar.style.width='100%';done();}else msg(msgSel,r.error||('Fehler '+x.status),'err');refresh();};
  x.onerror=()=>msg(msgSel,'Verbindung abgebrochen','err');
  const fd=new FormData();fd.append('file',f,f.name);x.send(fd);
}
function upZ(){upload('/api/update/zentrale','#fileZ','#progZ','#msgZ',()=>{msg('#msgZ','Installiert. Die Zentrale startet neu …','ok');setTimeout(()=>location.reload(),15000);});}
function upL(){upload('/api/update/slave','#fileL','#progL','#msgL',()=>{msg('#msgL','Slave-Firmware gespeichert. Jetzt „Alle Slaves aktualisieren“.','ok');$('#fileL').value='';});}

/* ---------- Update-Paket (.gbu) ----------
   Aufbau: "GBUPKG01" | Länge Kopf (uint32 LE) | Kopf (JSON) | Teile in Kopf-Reihenfolge.
   Kopf: {format:1, version, built, parts:[{role:"zentrale"|"slave", version, size, crc32}]}
   Der Browser steuert den Ablauf, weil die Zentrale nur Platz für eine Firmware zusätzlich hat:
   Slave-Firmware hochladen → Slaves aktualisieren → Zentrale → Slave-Firmware erneut speichern. */
var pkg=null,pkgBusy=false;
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
function crc32(u){let t=crc32.t,c;if(!t){t=crc32.t=new Uint32Array(256);for(let n=0;n<256;n++){c=n;for(let k=0;k<8;k++)c=c&1?0xEDB88320^(c>>>1):c>>>1;t[n]=c;}}
  c=0xFFFFFFFF;for(let i=0;i<u.length;i++)c=t[(c^u[i])&255]^(c>>>8);return((c^0xFFFFFFFF)>>>0).toString(16).padStart(8,'0');}
async function getState(){const ac=new AbortController(),t=setTimeout(()=>ac.abort(),4000);
  try{const r=await fetch('/api/state',{cache:'no-store',signal:ac.signal});return r.ok?await r.json():null;}catch(e){return null;}finally{clearTimeout(t);}}
$('#fileP').addEventListener('change',async()=>{
  pkg=null;$('#pkgSteps').hidden=true;msg('#pkgInfo','');
  const f=$('#fileP').files[0];if(!f){render();return;}
  try{
    const b=new Uint8Array(await f.arrayBuffer()),td=new TextDecoder();
    if(b.length<12||td.decode(b.subarray(0,8))!=='GBUPKG01')throw 'Das ist kein Gartenbahn-Update-Paket (.gbu).';
    const jl=(b[8]|b[9]<<8|b[10]<<16|b[11]<<24)>>>0;
    const h=JSON.parse(td.decode(b.subarray(12,12+jl)));
    if(h.format!==1)throw 'Dieses Paket ist für eine neuere Zentrale. Bitte zuerst die Zentrale per Flasher aktualisieren.';
    let off=12+jl;const parts={};
    for(const p of h.parts){const d=b.subarray(off,off+p.size);off+=p.size;
      if(d.length!==p.size||crc32(d)!==p.crc32)throw 'Das Paket ist beschädigt (Prüfsumme falsch). Bitte neu kopieren oder herunterladen.';
      if(d[0]!==0xE9)throw 'Das Paket enthält keine gültige ESP32-Firmware.';
      parts[p.role]={data:d,ver:p.version};}
    if(!parts.zentrale||!parts.slave)throw 'Das Paket ist unvollständig.';
    pkg={ver:h.version,built:h.built||'',z:parts.zentrale,s:parts.slave};
  }catch(e){msg('#pkgInfo',typeof e==='string'?e:'Die Datei konnte nicht gelesen werden.','err');}
  render();
});
function pkgPlan(){const devs=[...S.locos,...S.modules];
  return{upd:devs.filter(d=>d.online&&d.fw!==pkg.s.ver),off:devs.filter(d=>!d.online&&d.fw!==pkg.s.ver),z:S.fw!==pkg.z.ver};}
function pkgRender(){
  $('#pkgGo').disabled=!pkg||pkgBusy;
  if(!pkg||pkgBusy)return;
  const p=pkgPlan(),l=[];
  l.push('Paket '+pkg.ver+(pkg.built?' (gebaut '+pkg.built+')':'')+'.');
  l.push(p.z?'Zentrale: '+S.fw+' → '+pkg.z.ver+'.':'Zentrale ist schon aktuell.');
  l.push(p.upd.length?'Wird aktualisiert: '+p.upd.map(d=>d.name).join(', ')+'.':'Alle eingeschalteten Loks und Weichenmodule sind aktuell.');
  if(p.off.length)l.push('Ausgeschaltet: '+p.off.map(d=>d.name).join(', ')+' – später unten einzeln aktualisieren.');
  const nothing=!p.z&&!p.upd.length&&S.slavefw===pkg.s.ver;
  if(nothing){l.push('Es gibt nichts zu tun.');$('#pkgGo').disabled=true;}
  msg('#pkgInfo',l.join(' '),nothing?'ok':'');
}
function postFile(url,data,name,prog){return new Promise((res,rej)=>{const x=new XMLHttpRequest();x.open('POST',url);
  x.upload.onprogress=e=>{if(e.lengthComputable)prog(e.loaded/e.total);};
  x.onload=()=>{let r={};try{r=JSON.parse(x.responseText);}catch(e){}if(x.status===200&&r.ok)res();else rej(r.error||('Fehler '+x.status));};
  x.onerror=()=>rej('Verbindung zur Zentrale abgebrochen');
  const fd=new FormData();fd.append('file',new Blob([data],{type:'application/octet-stream'}),name);x.send(fd);});}
async function waitDevs(ver,macs,cb){
  const t0=Date.now(),limit=macs.length*200000+60000;
  for(;;){await sleep(2000);
    const st=await getState();if(!st){if(Date.now()-t0>limit)throw 'Zeitüberschreitung';continue;}
    const devs=[...st.locos,...st.modules].filter(d=>macs.includes(d.mac));
    const busy=devs.filter(d=>d.upd===1||d.upd===2),run=devs.find(d=>d.upd===2);
    if(!busy.length)return{done:devs.filter(d=>d.fw===ver).map(d=>d.name),fail:devs.filter(d=>d.fw!==ver).map(d=>d.name)};
    cb((run?run.name+' lädt und startet neu … ':'')+'noch '+busy.length+' von '+macs.length);
    if(Date.now()-t0>limit)throw 'Zeitüberschreitung beim Aktualisieren der Geräte';
  }}
async function waitZentrale(ver){const t0=Date.now();await sleep(5000);
  for(;;){const st=await getState();if(st&&st.fw===ver)return;
    if(Date.now()-t0>150000)throw 'Die Zentrale meldet sich nicht zurück. Handy ggf. neu mit dem Gartenbahn-WLAN verbinden und die Seite neu laden.';
    await sleep(2000);}}
/* ---------- Update von GitHub ---------- */
function ghRender(){
  const g=S.gh,box=$('#ghBox');if(!box)return;
  $('#ghCard').hidden=!g;if(!g)return;
  $('#ghKey').textContent=g.key||'?';
  const n=S.net||{},home=n.homeState==='ok',fin=g.st==='done'&&(S.fw===g.latest||!g.latest),busy=['checking','download','verify','phase2','done'].includes(g.st)&&!fin;
  const bar=`<div class="prog"><i style="width:${g.prog|0}%"></i></div>`;
  const rel=v=>`https://github.com/${g.repo}/releases/tag/v${v}`;
  let h='';
  if(g.testkey)h+='<div class="warnbox">⚠ <b>Testschlüssel:</b> Diese Firmware nimmt nur Pakete mit dem Entwicklungs-Schlüssel an. Nicht für den Alltag.</div>';
  if(!g.en)h+='<p class="mute">In dieser Firmware abgeschaltet.</p>';
  else{
    if(!home&&!busy)h+='<p class="mute">Nur mit Verbindung zum Heimnetz möglich (oben unter „Heimnetz“ einrichten).</p>';
    if(S.fwpend)h+='<p class="mute">Die neue Firmware läuft noch auf Probe und wird nach 20 s ohne Fehler bestätigt.</p>';
    switch(g.st){
      case 'checking':h+='<p><span class="spin" style="display:inline-block;vertical-align:middle"></span> Frage GitHub nach der neuesten Version …</p>';break;
      case 'current':h+=`<p>✅ ${esc(S.fw)} ist die neueste Version.</p>`;break;
      case 'available':h+=`<p><b>Version ${esc(g.latest)} verfügbar</b> (installiert: ${esc(S.fw)}) · <a href="${rel(g.latest)}" target="_blank" rel="noopener">Was ist neu?</a></p>
        <button class="btn pri" onclick="ghInstall()"${home?'':' disabled'}>Jetzt installieren</button>`;break;
      case 'download':h+=`<p>Lade Version ${esc(g.latest)} von GitHub … ${g.prog|0} %</p>${bar}`;break;
      case 'verify':h+='<p><span class="spin" style="display:inline-block;vertical-align:middle"></span> Prüfe die Signatur …</p>';break;
      case 'done':h+=fin?'<p>✅ Update abgeschlossen. Loks und Weichenmodule werden unten aktualisiert.</p>'
        :'<p>✅ Signatur gültig, Zentrale installiert. Sie startet jetzt neu (Seite lädt gleich neu) …</p>';break;
      case 'phase2':h+=`<p>Zentrale läuft mit ${esc(S.fw)}. Lade und prüfe die Slave-Firmware … ${g.prog|0} %</p>${bar}`;break;
      case 'error':h+=`<div class="msg err">❌ ${esc(g.err)}</div><p class="mute">Die laufende Firmware bleibt unverändert, solange die Signatur nicht geprüft ist.
        Alternativ das Paket von der <a href="https://github.com/${g.repo}/releases/latest" target="_blank" rel="noopener">Release-Seite</a> laden und unten hochladen.</p>`;break;
    }
    if(!busy&&g.st!=='available')h+=`<button class="btn" onclick="ghCheck()"${home?'':' disabled'}>Nach Update suchen</button>`;
  }
  if(box.dataset.h!==h){box.innerHTML=h;box.dataset.h=h;}
  if(g.st==='done'&&g.latest&&S.fw!==g.latest&&!ghReload){ghReload=true;setTimeout(()=>location.reload(),20000);}
}
let ghReload=false;
async function ghCheck(){const r=await api('/api/gh/check',{});if(!r.ok)alert(r.error||'Fehler');refresh();}
async function ghInstall(){
  const v=S.gh&&S.gh.latest;if(!v)return;
  if(!confirm('Version '+v+' von GitHub installieren?\n\nAlle Loks halten an. Die Zentrale lädt das Paket, prüft die Signatur und startet neu.'
    +' Danach lädt sie die Lok-Firmware und aktualisiert alle eingeschalteten Loks und Weichenmodule. Das dauert einige Minuten.'))return;
  const r=await api('/api/gh/install',{ver:v});if(!r.ok)alert(r.error||'Fehler');refresh();
}
async function runPkg(){
  if(!pkg||pkgBusy)return;
  const P=pkg,pl=pkgPlan();
  if(!confirm('Update auf '+P.ver+' starten?\n\nAlle Loks halten an. Diese Seite bis zum Ende offen lassen.'))return;
  pkgBusy=true;render();msg('#pkgInfo','');
  const steps=[
    {t:'Slave-Firmware zur Zentrale übertragen',on:pl.upd.length>0||(!pl.z&&S.slavefw!==P.s.ver)},
    {t:'Loks und Weichenmodule aktualisieren',on:pl.upd.length>0},
    {t:'Zentrale aktualisieren und neu starten',on:pl.z},
    {t:'Slave-Firmware für später speichern',on:pl.z}];
  const show=(i,st,x)=>{if(i>=0){if(st!==undefined)steps[i].st=st;if(x!==undefined)steps[i].x=x;}
    $('#pkgSteps').innerHTML=steps.map(s=>`<div class="${s.st==='act'?'act':s.on?'':'skip'}"><span>${{act:'⏳',ok:'✅',err:'❌'}[s.st]||(s.on?'•':'–')}</span>
      <span>${esc(s.t)}${s.x?'<small class="mute" style="display:block;font-weight:400">'+esc(s.x)+'</small>':''}</span></div>`).join('');};
  $('#pkgSteps').hidden=false;show(-1);
  let warn='';
  try{
    if(steps[0].on){show(0,'act','');await postFile('/api/update/slave',P.s.data,'slave.bin',p=>show(0,'act',Math.round(p*100)+' %'));show(0,'ok','');}
    if(steps[1].on){show(1,'act','starte …');
      const r=await api('/api/devupdate',{all:1});
      if(!r.ok)throw r.error||'Update der Geräte konnte nicht gestartet werden';
      const res=await waitDevs(P.s.ver,pl.upd.map(d=>d.mac),x=>show(1,'act',x));
      if(res.fail.length){warn='Nicht aktualisiert: '+res.fail.join(', ')+'. Später unten einzeln aktualisieren.';show(1,'err',warn);}
      else show(1,'ok',res.done.join(', '));}
    if(steps[2].on){show(2,'act','');
      await postFile('/api/update/zentrale',P.z.data,'zentrale.bin',p=>show(2,'act','übertrage '+Math.round(p*100)+' %'));
      show(2,'act','Neustart … (das Handy verbindet sich ggf. kurz neu)');await waitZentrale(P.z.ver);show(2,'ok','');
      show(3,'act','');await postFile('/api/update/slave',P.s.data,'slave.bin',p=>show(3,'act',Math.round(p*100)+' %'));show(3,'ok','');}
    msg('#pkgInfo',warn?'Fertig, mit Hinweis: '+warn:'Fertig – alles ist auf Version '+P.ver+'.'+(pl.z?' Die Seite lädt gleich neu.':''),warn?'':'ok');
  }catch(e){const i=steps.findIndex(s=>s.st==='act');if(i>=0)show(i,'err',String(e));
    msg('#pkgInfo','Update abgebrochen: '+e+' Es ist nichts kaputt – das Paket kann einfach erneut gestartet werden.','err');}
  pkgBusy=false;pkg=null;$('#fileP').value='';
  if(pl.z)setTimeout(()=>location.reload(),5000);else refresh();
}
</script>
</body>
</html>)rawliteral";
