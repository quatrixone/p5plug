#pragma once
#include <Arduino.h>
const char ASSET_HTML[] PROGMEM = R"PANDA(<!doctype html>
<html lang="sk">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#101924">
  <title>p5plug · PlayStation Hub</title>
  <link rel="stylesheet" href="/style.css">
  <script defer src="/app.js"></script>
</head>
<body>
  <main id="loginPage" hidden>
    <form id="loginForm" class="console-panel">
      <div class="brand"><div class="brandmark" aria-hidden="true">P</div><div><strong>P5PLUG</strong><small>PLAYSTATION HUB</small></div></div>

      <h1>Prihlásenie</h1>
      <label>Meno<input name="username" autocomplete="username" required value="admin"></label>
      <label>Heslo<input name="password" type="password" autocomplete="current-password" required></label>
      <p id="loginError" role="alert"></p>
      <button class="button primary">Prihlásiť sa</button>
    </form>
  </main>
  <div class="shell" hidden>
    <aside class="sidebar">
      <div class="brand"><div class="brandmark" aria-hidden="true">P</div><div><strong>P5PLUG</strong><small>PLAYSTATION HUB</small></div></div>

      <nav aria-label="Hlavná navigácia">
        <a href="#dashboard" data-tab="dashboard">Dashboard</a>
        <a href="#remoteplay" data-tab="remoteplay">Remote Play</a>
        <a href="#payloads" data-tab="payloads">Payloady</a>
        <a href="#console" data-tab="console">PlayStation</a>
        <a href="#devices" data-tab="devices">Zásuvky</a>
      </nav>
      <div class="hub-panel"><span class="led"></span><div><b id="hubName">Pripájanie</b><small id="hubPlatform">Lokálny hub</small></div></div>

      <button id="logout" class="button secondary" hidden>Odhlásiť sa</button>
    </aside>
    <main>
      <header class="topbar">
        <h1 id="pageTitle">Dashboard</h1>
        <div class="actions">
          <button id="refresh" class="button secondary" type="button">↻ Obnoviť</button>
          <button id="add" class="button primary" type="button" hidden>＋ Pridať zásuvku</button>
        </div>
      </header>
      <section id="dashboard" data-page>
        <div class="overview">
          <article class="console-panel">
            <h2 id="overviewTitle">PlayStation</h2>
            <p id="overviewState" class="subtitle"></p>
            <div class="console-actions">
              <a class="button primary" id="overviewRemote" href="#remoteplay" hidden>Remote Play</a>
              <a class="button secondary" href="#console">Ovládanie</a>
              <a class="button secondary" id="overviewPayload" href="#payloads" hidden>Payloady</a>
            </div>
          </article>
          <article class="console-panel">
            <h2>Zásuvky</h2>
            <p id="lastUpdate" class="subtitle">Čakám na načítanie</p>
            <div class="console-actions"><a class="button secondary" href="#devices">Zobraziť zásuvky</a></div>
          </article>
        </div>
        <section class="summary" aria-label="Prehľad">
        <article class="metric"><span class="metric-label">Zariadenia</span><strong id="total">—</strong><small>Pridané do hubu</small></article>
        <article class="metric"><span class="metric-label"><span class="dot green"></span> Zapnuté</span><strong id="onCount">—</strong><small>Potvrdený stav</small></article>
        <article class="metric"><span class="metric-label"><span class="dot gray"></span> Vypnuté</span><strong id="offCount">—</strong><small>Potvrdený stav</small></article>
        <article class="metric"><span class="metric-label"><span class="dot orange"></span> Nedostupné</span><strong id="unknownCount">—</strong><small>Bez potvrdenia</small></article>
      </section>

      </section>
      <section id="ps5" hidden>
        <p id="ps5State" class="subtitle"></p>
        <p id="ps5Notice" role="status"></p>
        <fieldset id="ps5Controls">
          <section id="remoteplay" data-page hidden>
            <div class="console-panel">
              <h2>Nastavenia PS5</h2>
              <form id="ps5Settings" class="form-grid">
              <label>IP adresa PS5<input id="ps5Ip" required maxlength="15" placeholder="192.168.1.50"></label>
              <button class="button secondary">Uložiť adresu</button>
            </form>

            </div>
            <div class="console-panel">
              <h2>Spárovať PS5 pre Remote Play</h2>
              <div class="console-actions" role="group" aria-label="Stav účtu">
                <button class="button primary" type="button" id="activated" aria-pressed="true">PSN aktivovaný</button>
                <button class="button secondary" type="button" id="offline" aria-pressed="false">Neaktivovaný / Offline</button>
              </div>
              <div class="console-actions" role="group" aria-label="Spôsob párovania">
                <button class="button primary" type="button" id="automatic" aria-pressed="true">Jailbreak · Automaticky</button>
                <button class="button secondary" type="button" id="manual" aria-pressed="false">Bez jailbreaku · Ručne</button>
              </div>
              <p id="pairInfo" class="subtitle"></p>
              <div id="autoPair">
                <button class="button primary" id="pairNow" type="button">Spárovať jedným kliknutím</button>
                <details id="pairSteps">
                  <summary>Jednotlivé kroky</summary>
                  <div class="console-actions">
                    <button class="button secondary" type="button" id="activateAccount">Skontrolovať / aktivovať účet</button>
                    <button class="button secondary" type="button" id="getPin">Získať PIN z PS5</button>
                    <button class="button secondary" type="button" id="pairPin">Spárovať získaným PIN-om</button>
                  </div>
                </details>
              </div>
              <div id="accountDetails">
                <h3>Účet PSN</h3>
                <div class="console-actions">
                  <a class="button primary" id="sonyLogin" target="_blank" rel="noopener noreferrer">Open Sony login</a>
                  <button type="button" class="button secondary" id="manualAccount" aria-controls="manualAccountForm" aria-expanded="false">Zadať PSN ID ručne</button>
                  <button type="button" class="button secondary" id="sonyForget" hidden>Odpojiť účet</button>
                </div>
                <p id="sonyStatus" class="help" role="status"></p>
                <form id="sonyForm" class="form-grid" hidden>
                  <label class="wide">Návratová URL po prihlásení
                    <input type="url" id="sonyUrl" required autocomplete="off" spellcheck="false" maxlength="4096" placeholder="https://remoteplay.dl.playstation.net/remoteplay/redirect?code=…">
                  </label>
                  <button class="button primary wide">Prepojiť účet</button>
                </form>
                <form id="manualAccountForm" class="form-grid" hidden>
                  <label>ID účtu PSN<input id="ps5Account" required maxlength="20" placeholder="Číslo alebo Base64" autocomplete="off" spellcheck="false"></label>
                  <button class="button primary">Prepojiť účet</button>
                </form>
              </div>
              <form id="ps5Pair" class="form-grid" hidden>
                <label>Kód z PS5<input id="ps5Pin" required inputmode="numeric" pattern="[0-9]{4} ?[0-9]{4}" maxlength="9" placeholder="1234 5678" autocomplete="off"></label>
                <button class="button primary">Spárovať cez PIN</button>
              </form>
              <button id="forgetPair" class="button secondary" type="button" hidden>Odstrániť párovanie</button>
            </div>
            <div class="console-panel">
              <h2>Ovládač</h2>
              <div class="console-actions">
              <button class="button secondary" data-ps5="wake">Prebudiť PS5</button>
              <button class="button secondary" data-ps5="connect">Pripojiť ovládač</button>
              <button class="button secondary" data-ps5="stop">Odpojiť</button>
            </div>
            <div id="ps5Pad" hidden><div class="console-actions" id="ps5Buttons"></div></div>

            </div>
          </section>
          <section id="payloads" data-page hidden class="console-panel">
            <h2>Odoslať súbor na PS5</h2>
            <form id="ps5Payload" class="form-grid">
              <label>Payload pre PS5 (.elf alebo .bin)<input id="ps5File" type="file" accept=".elf,.bin" required></label>
              <button class="button primary">Odoslať payload</button>
              <p class="help wide">Na konzole musí bežať prijímač payloadov na porte 9021.</p>
            </form>

          </section>
        </fieldset>
      </section>
      <section class="console-panel" id="console" data-page hidden aria-label="Ovládanie PlayStation">
        <div class="console-head">
          <div class="console-title"><span class="console-icon" aria-hidden="true">⌁</span><div><h2 id="consoleTitle">PlayStation</h2><p id="consoleState">Pripájanie k PS Reactor…</p></div></div>
          <a class="button secondary" id="reactorLink" target="_blank" rel="noopener noreferrer" hidden>Otvoriť PS Reactor ↗</a>
        </div>
        <div class="console-info" id="consoleInfo" hidden>
          <div><small>Reactor</small><strong id="reactorVersion">—</strong></div>
          <div><small>Automatický pass</small><strong id="autoPass">—</strong></div>
          <div><small>Aktívna operácia</small><strong id="reactorHolder">—</strong></div>
          <div><small>Posledný výsledok</small><strong id="reactorResult">—</strong></div>
        </div>
        <div id="consoleActions" class="console-actions">
          <button class="button primary" data-action="wake" disabled>Prebudiť</button>
          <button class="button secondary" data-action="rest" disabled>Režim odpočinku</button>
          <button class="button secondary" data-action="restart" disabled>Reštartovať</button>
          <button class="button secondary" data-action="bt_wake" disabled hidden>Zapnúť cez Bluetooth</button>
          <button class="button secondary" data-action="recovery_key" disabled hidden>Odoslať kláves obnovy</button>
          <div id="hidControls" hidden>
            <label for="hidKey">USB klávesnica</label>
            <select id="hidKey">
              <option value="enter">Enter</option><option value="escape">Esc</option><option value="space">Space</option>
              <option value="tab">Tab</option><option value="backspace">Backspace</option>
              <option value="up">↑</option><option value="down">↓</option><option value="left">←</option><option value="right">→</option>
              <option value="f1">F1</option><option value="f2">F2</option><option value="f3">F3</option><option value="f4">F4</option>
              <option value="f5">F5</option><option value="f6">F6</option><option value="f7">F7</option><option value="f8">F8</option>
              <option value="f9">F9</option><option value="f10">F10</option><option value="f11">F11</option><option value="f12">F12</option>
            </select>
            <button class="button secondary" data-action="hid_macro" disabled>Odoslať kláves</button>
          </div>
          <button class="button secondary" data-action="auto_on" disabled>Zapnúť auto pass</button>
          <button class="button secondary" data-action="auto_off" disabled>Pozastaviť auto pass</button>
          <button class="button secondary" data-action="stop_pass" disabled>Zastaviť pass</button>
        </div>
        <p id="consoleNotice" role="status" hidden></p>
        <div class="console-plugins" id="consolePlugins" hidden><h3>Pluginy Reactor</h3><div id="pluginList"></div></div>
        <p class="console-warning">Nevypínaj napájanie bežiacej konzoly ani v režime odpočinku. Zásuvka nenahrádza bezpečné vypnutie konzoly.</p>
      </section>

      <section id="devices" data-page hidden aria-label="Zoznam zásuviek">
        <div class="section-head"><h2>Zariadenia</h2><div class="filters"><label for="filter" class="sr-only">Filtrovať stav</label><select id="filter"><option value="all">Všetky zariadenia</option><option value="on">Zapnuté</option><option value="off">Vypnuté</option><option value="unknown">Nedostupné</option></select></div></div>
        <p id="notice" role="status" hidden></p>
        <div id="grid" class="grid" aria-live="polite"></div>
        <div id="empty" class="empty" hidden><div class="plug-icon" aria-hidden="true"></div><h3>Zatiaľ tu nemáš zásuvky</h3><p>Pridaj zásuvku podľa IP adresy alebo si vytvor testovaciu simuláciu.</p><button class="button primary" id="emptyAdd">＋ Pridať zariadenie</button></div>
      </section>

    </main>
  </div>
  <dialog id="dialog">
    <form id="deviceForm">
      <div class="dialog-head"><div><p class="eyebrow">NOVÉ ZARIADENIE</p><h2>Pridať zásuvku</h2></div><button id="close" class="icon-button" type="button" aria-label="Zavrieť">×</button></div>
      <div class="form-grid">
        <label>Názov<input name="name" required maxlength="64" placeholder="Napr. Pracovný stôl"></label>
        <label>Miestnosť<input name="room" maxlength="64" placeholder="Pracovňa"></label>
        <label class="wide">Konektor<select name="provider" id="provider"></select></label>
        <p class="wide help" id="providerHelp"></p>
        <label class="wide field" data-for="shelly1 shelly2 tasmota tuya home_assistant homey bridge">IP adresa / port<input name="host" maxlength="64" placeholder="192.168.1.50" required></label>
        <label class="field" data-for="shelly1 shelly2 tasmota tuya">Kanál / DPS<input name="channel" type="number" min="0" max="255" required></label>
        <label class="field" data-for="tuya">Verzia protokolu<select name="version"><option>3.1</option><option>3.2</option><option selected>3.3</option><option>3.4</option><option>3.5</option></select></label>
        <label class="wide field" data-for="tuya home_assistant homey bridge">ID zariadenia / entita<input name="device_id" maxlength="128" required placeholder="switch.zasuvka"></label>
        <div class="wide field" data-for="matter"><label>Spárovaná Matter zásuvka<select id="matterOutlet" name="matter_outlet" required></select></label><div class="actions"><button type="button" class="button secondary" id="matterReload">Načítať zásuvky</button><button type="button" class="button secondary" id="matterPair">Spárovať Matter</button></div><p class="help" id="matterListStatus" role="status"></p></div>
        <label class="wide field" data-for="tuya">Local Key<input name="local_key" type="password" maxlength="16" minlength="16" autocomplete="off" required></label>
        <label class="field" data-for="shelly1 shelly2 tasmota">Používateľ (voliteľné)<input name="username" maxlength="64" autocomplete="off"></label>
        <label class="field" data-for="shelly1 shelly2 tasmota">Heslo (voliteľné)<input name="password" type="password" maxlength="128" autocomplete="off"></label>
        <label class="wide field" data-for="home_assistant homey bridge">API token / heslo hubu<input name="token" type="password" maxlength="512" autocomplete="off" required></label>
      </div>
      <p class="error" id="formError" role="alert" hidden></p>
      <div class="dialog-actions"><button class="button secondary" id="cancel" type="button">Zrušiť</button><button class="button primary" id="save" type="submit">Pridať zásuvku</button></div>
    </form>
  </dialog>
  <dialog id="matterDialog">
    <form id="matterForm">
      <div class="dialog-head"><div><h2>Spárovať Matter zásuvku</h2><p class="help">V Google Home otvor nastavenia Matter zariadenia a vytvor nový párovací kód.</p></div><button type="button" class="icon-button" id="matterClose" aria-label="Zavrieť">×</button></div>
      <div class="form-grid">
        <label class="wide">Matter pairing code<input name="code" required maxlength="253" placeholder="MT:… / 11- alebo 21-miestny kód" autocomplete="off"></label>
        <label class="wide"><span>Spôsob párovania</span><select name="network_only" id="matterMode"><option value="true">Už pripojené k sieti (Multi-Admin)</option><option value="false">Nové Wi-Fi zariadenie (BLE)</option></select></label>
        <label class="wide" id="matterWifi" hidden>Wi-Fi SSID<input name="ssid" maxlength="32" autocomplete="off" disabled></label>
        <label class="wide" id="matterPassword" hidden>Wi-Fi heslo<input name="password" maxlength="64" type="password" autocomplete="off" disabled></label>
      </div>
      <p class="help" id="matterPairStatus" role="status"></p>
      <div class="dialog-actions"><button type="button" class="button secondary" id="matterCancel">Zrušiť</button><button type="submit" class="button primary" id="matterSubmit">Spárovať</button></div>
    </form>
  </dialog>
  <template id="cardTemplate"><article class="device-card"><div class="device-top"><div class="plug-icon" aria-hidden="true"></div><span class="status"></span></div><h3 class="name"></h3><p class="room"></p><div class="detail"><span class="provider"></span><span class="power"></span></div><div class="device-bottom"><div><small>Napájanie</small><strong class="powerText"></strong></div><button class="toggle" role="switch" aria-checked="false" aria-label="Zmeniť stav zásuvky"><span></span></button></div><div class="card-footer"><button class="text-button check" type="button">Overiť stav</button><button class="text-button copy-id" type="button">ID</button><button class="text-button remove" type="button">Odstrániť</button></div><p class="device-error" hidden></p></article></template>
</body>
</html>
)PANDA";
const char ASSET_CSS[] PROGMEM = R"PANDA(:root{color-scheme:dark;--bg:#0e151f;--surface:#152130;--line:#25364a;--text:#eef4fb;--muted:#91a5bd;--blue:#6ca9ff;--green:#57e7b0;--orange:#f2b87d;font:15px/1.5 system-ui,-apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}*{box-sizing:border-box}body{margin:0;background:radial-gradient(ellipse at 76% 0%,#1a2c46 0%,transparent 42%),var(--bg);color:var(--text);min-height:100vh}button,input,select{font:inherit}button{cursor:pointer}button:disabled{opacity:.52;cursor:not-allowed}button:focus-visible,a:focus-visible,input:focus-visible,select:focus-visible{outline:2px solid var(--blue);outline-offset:3px}button:hover:not(:disabled){filter:brightness(1.13)}.shell{min-height:100vh;display:grid;grid-template-columns:230px 1fr}.sidebar{position:sticky;top:0;height:100vh;border-right:1px solid var(--line);background:#101a27a8;display:flex;flex-direction:column;padding:28px 20px;gap:46px}.brand{display:flex;align-items:center;gap:12px}.brandmark{background:linear-gradient(145deg,#96c8ff,#3479ef);color:#fff;font-size:26px;font-weight:850;font-style:italic;display:grid;place-items:center;width:40px;height:40px;border-radius:12px;box-shadow:0 6px 20px #3678f224}.brand strong{font-size:13px;letter-spacing:1.6px}.brand small{display:block;color:var(--muted);font-size:10px;letter-spacing:2px}.sidebar nav{display:grid;gap:6px}.sidebar nav a{padding:12px 14px;border:1px solid transparent;display:flex;gap:12px;align-items:center;text-decoration:none;color:var(--muted);border-radius:11px;font-weight:600}.sidebar nav a.selected{background:#203653;border-color:#2d496a;color:#c5e0ff}.navmark{width:18px;font-size:19px;color:var(--blue)}.hub-panel{margin-top:auto;display:flex;align-items:center;gap:10px;border:1px solid var(--line);border-radius:13px;background:#121d2b;padding:12px}.hub-panel b{font-size:12px}.hub-panel small{display:block;font-size:11px;color:var(--muted)}.led,.dot{display:inline-block;width:8px;height:8px;border-radius:50%;background:#738398;flex-shrink:0}.led.online,.green{background:var(--green);box-shadow:0 0 10px #57e7b045}.orange{background:var(--orange)}main{max-width:1450px;width:100%;margin:auto;padding:44px 40px 20px;align-self:start}.topbar{display:flex;align-items:center;justify-content:space-between;gap:24px;margin-bottom:32px}.eyebrow{font-size:11px;font-weight:700;letter-spacing:1.7px;color:var(--blue);margin:0 0 9px}h1{font-size:clamp(26px,3vw,38px);line-height:1.15;letter-spacing:-1.1px;margin:0}h2{font-size:23px;margin:0;letter-spacing:-.4px}h3{margin:0}.subtitle,.section-head p{margin:7px 0 0;color:var(--muted)}.actions,.dialog-actions{display:flex;gap:10px;flex-shrink:0}.button{border:1px solid #354c65;border-radius:10px;padding:10px 15px;font-weight:650;white-space:nowrap}.primary{color:#061427;background:linear-gradient(135deg,#82beff,#5893f5);border-color:#82b5ff}.secondary{background:#172536;color:var(--text)}.summary{display:grid;grid-template-columns:repeat(4,1fr);gap:13px;margin-bottom:38px}.metric{border:1px solid var(--line);border-radius:15px;background:linear-gradient(145deg,#1c2a3c,#152130);padding:19px}.metric-label{color:var(--muted);font-weight:600;font-size:13px;display:flex;gap:8px;align-items:center}.metric strong{display:block;font-size:32px;line-height:1.3;margin:10px 0 2px;font-weight:700;font-variant-numeric:tabular-nums}.metric small{color:var(--muted);font-size:12px}.section-head{display:flex;justify-content:space-between;align-items:center;gap:12px;margin-bottom:18px}.section-head p{font-size:12px}.grid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:15px}.device-card{border:1px solid var(--line);padding:19px;background:linear-gradient(155deg,#1a293a,#142130);border-radius:17px;min-width:0;box-shadow:0 8px 18px #0000000d}.device-card.active{border-color:#365b83;background:linear-gradient(155deg,#213651,#152336)}.device-top,.detail,.device-bottom,.card-footer{display:flex;justify-content:space-between;align-items:center;gap:10px}.device-top{margin-bottom:18px}.plug-icon{width:48px;height:48px;display:grid;place-items:center;border-radius:13px;position:relative;background:#23384e;flex-shrink:0}.plug-icon::before{content:"";width:20px;height:20px;border:2px solid #91b9ef;border-radius:50%;background:radial-gradient(circle at 32% 50%,#91b9ef 0 1.5px,transparent 2.5px),radial-gradient(circle at 68% 50%,#91b9ef 0 1.5px,transparent 2.5px)}.active .plug-icon{background:#2e5078}.active .plug-icon::before{border-color:#c1deff}.status{border:1px solid #3b4b60;color:#a6b3c7;font-weight:700;font-size:10px;text-transform:uppercase;letter-spacing:.7px;border-radius:99px;padding:5px 8px;white-space:nowrap}.active .status{color:var(--green);border-color:#2a6555;background:#204337}.offline .status{color:var(--orange);border-color:#634b37;background:#352d29}.name{font-size:18px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}.room{font-size:13px;color:var(--muted);margin:4px 0 14px;min-height:19px}.detail{font-size:12px;color:#a6b9ce;padding-bottom:15px;border-bottom:1px solid var(--line)}.provider{padding:4px 7px;background:#22344a;border-radius:6px}.power{white-space:nowrap}.device-bottom{padding:14px 0}.device-bottom small{display:block;color:var(--muted);font-size:11px}.device-bottom strong{display:block;font-size:15px}.toggle{width:47px;height:28px;position:relative;border:1px solid #466079;background:#33475d;border-radius:20px;flex-shrink:0;transition:.15s}.toggle span{position:absolute;width:18px;height:18px;border-radius:100%;left:4px;top:4px;background:#c7d4e5;transition:.15s}.toggle[aria-checked=true]{background:#69a5ff;border-color:#80b8ff}.toggle[aria-checked=true] span{left:23px;background:#102640}.card-footer{border-top:1px solid var(--line);padding-top:10px}.text-button{background:none;border:0;color:var(--muted);font-size:12px;padding:4px 0}.text-button.check{color:var(--blue)}.text-button.remove:hover{color:#ffa0a5}.device-error{font-size:12px;color:var(--orange);margin:8px 0 0;overflow-wrap:anywhere}.empty{border:1px dashed #3d5269;border-radius:17px;text-align:center;padding:56px 18px;margin-top:12px}.empty .plug-icon{margin:0 auto 15px}.empty p{color:var(--muted);margin:8px 0 22px}footer{color:#71889f;font-size:12px;margin-top:42px;border-top:1px solid var(--line);padding-top:21px}.sr-only{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0,0,0,0)}select,input{color:var(--text);border:1px solid #354c65;border-radius:9px;background:#101b29;padding:10px 12px;width:100%;min-width:0}input::placeholder{color:#66819e}dialog{border:1px solid #3b5270;background:#162334;color:var(--text);border-radius:19px;padding:24px;width:min(540px,calc(100% - 24px));max-height:90vh;overflow:auto;box-shadow:0 30px 90px #0008}dialog::backdrop{background:#060d17b9;backdrop-filter:blur(4px)}.dialog-head{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:20px}.icon-button{width:35px;height:35px;border:1px solid var(--line);border-radius:10px;background:#223448;color:var(--text);font-size:24px;line-height:1}.form-grid{display:grid;grid-template-columns:1fr 1fr;gap:14px}.form-grid label{display:grid;gap:5px;font-size:12px;font-weight:600;color:#b9c9dc}.wide{grid-column:1/-1}.help{font-size:12px;margin:0;color:var(--muted)}.dialog-actions{justify-content:flex-end;margin-top:24px}.error,#notice{padding:10px 12px;border:1px solid #805143;color:#ffcab0;border-radius:10px;background:#36262a;font-size:13px}#notice{margin:0 0 14px}[hidden]{display:none!important}@media(max-width:1050px){.grid{grid-template-columns:repeat(2,minmax(0,1fr))}.sidebar{width:190px;padding:24px 14px}.shell{grid-template-columns:190px 1fr}main{padding:32px 26px}.metric{padding:14px}}@media(max-width:760px){.shell{display:block}.sidebar{height:auto;position:static;width:auto;flex-direction:row;align-items:center;padding:12px 16px;gap:12px;border-bottom:1px solid var(--line);border-right:none}.hub-panel{margin:0 0 0 auto;padding:8px;border:none;background:none}.hub-panel small{display:none}.brandmark{width:32px;height:32px;font-size:21px}.brand strong{font-size:11px}main{padding:25px 16px}.topbar{align-items:flex-start;flex-direction:column;gap:16px;margin-bottom:22px}.summary{grid-template-columns:repeat(2,1fr);margin-bottom:26px;gap:10px}.metric strong{font-size:28px}.grid{gap:10px}.device-card{padding:13px}.device-top{margin-bottom:13px}.name{font-size:16px}.detail{gap:5px}.section-head{align-items:end}.filters select{max-width:150px}}@media(max-width:420px){.grid{grid-template-columns:1fr}.form-grid{grid-template-columns:1fr}.wide{grid-column:auto}.device-card{padding:18px}.metric small{font-size:11px}}

.console-panel{padding:24px;margin-bottom:28px;border:1px solid #426795;background:linear-gradient(145deg,#192e48,#142437 70%);border-radius:18px}
.console-head,.console-title{display:flex;align-items:center;gap:14px}.console-head{justify-content:space-between;flex-wrap:wrap}.console-title h2{margin:0 0 4px;font-size:23px}.console-title p{margin:0;color:#a8bed6;font-size:13px}.console-icon{display:grid;place-items:center;width:52px;height:52px;background:#284e80;border:1px solid #4b78b6;border-radius:14px;color:#b1d4ff;font-size:35px;font-weight:700;flex-shrink:0}.console-head a{text-decoration:none;display:inline-flex;align-items:center}
.console-info{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:12px;margin:22px 0}.console-info>div{background:#101f31;border:1px solid #2e4663;border-radius:11px;padding:12px;min-width:0}.console-info small,.console-info strong{display:block;overflow-wrap:anywhere}.console-info small{color:#8da7c3;margin-bottom:6px;font-size:12px}.console-info strong{font-size:14px}
.console-actions{display:flex;flex-wrap:wrap;gap:9px;margin-top:18px}.console-actions .button{font-size:13px}.console-plugins{margin-top:20px}.console-plugins h3{margin:0 0 9px;font-size:13px;color:#b0c9e6}#pluginList{display:flex;flex-wrap:wrap;gap:7px}.plugin-chip{border-radius:7px;background:#26415e;font-size:12px;padding:6px 9px;overflow-wrap:anywhere}.console-warning{color:#afbbcc;font-size:12px;margin:18px 0 0;line-height:1.55}#consoleNotice{font-size:13px;overflow-wrap:anywhere;color:#c4dfff;margin:14px 0}.console-actions button:disabled{opacity:.42}
@media(max-width:760px){.console-panel{padding:16px;margin-bottom:22px}.console-info{grid-template-columns:repeat(2,minmax(0,1fr));gap:8px}.console-title h2{font-size:20px}.console-actions .button{padding:9px 11px}}

#hidControls:not([hidden]){display:flex;align-items:center;gap:8px;flex-wrap:wrap}
#hidControls label{font-size:.8rem;color:var(--muted)}
#hidControls select{width:auto;min-width:80px}

main { min-width: 0; }
.sidebar nav a:hover { background: #192b40; color: var(--text); }
.button { text-decoration: none; text-align: center; }
.overview { display: grid; grid-template-columns: 1.4fr 1fr; gap: 16px; }
.overview .console-panel { display: flex; flex-direction: column; min-width: 0; }
.overview .console-actions { margin-top: auto; padding-top: 20px; }
#ps5Controls { border: 0; padding: 0; margin: 0; min-width: 0; }
#ps5 .form-grid { margin-top: 16px; align-items: end; grid-template-columns: repeat(2,minmax(0,1fr)); }
#ps5State { margin: 0 0 16px; }
#ps5Notice { color: #b7d7ff; }
#ps5Notice:empty { display: none; }
#ps5File { max-width: 100%; }
#loginPage { min-height: 100dvh; display: grid; place-items: center; padding: 20px; }
#loginForm { width: min(100%,400px); display: grid; gap: 20px; margin: 0; padding: 32px; }
#loginForm h1 { font-size: 26px; }
#loginForm label { display: grid; gap: 6px; font-size: 14px; color: #c1d3e6; }
#loginError { margin: 0; color: #ffcab0; }
#loginError:empty { display: none; }
@media(max-width: 900px) {
  .overview { grid-template-columns: 1fr; gap: 0; }
}
@media(max-width: 760px) {
  .sidebar { display: grid; grid-template-columns: 1fr auto auto; gap: 12px; }
  .sidebar nav { display: grid; grid-column: 1/-1; grid-row: 2; grid-template-columns: repeat(3,minmax(0,1fr)); gap: 5px; }
  .sidebar nav a { font-size: 13px; padding: 9px 3px; justify-content: center; }
  .sidebar .hub-panel { padding: 0; }
  .sidebar #logout { padding: 7px 8px; font-size: 12px; }
  .topbar { flex-direction: row; align-items: center; flex-wrap: wrap; }
  .topbar .button { font-size: 13px; padding: 8px 10px; }
  #ps5 .form-grid { grid-template-columns: 1fr; }
  #loginForm { padding: 24px; }
}
@media(max-width: 390px) {
  .sidebar .brand small { display: none; }
  .sidebar .hub-panel { font-size: 11px; }
  .sidebar nav a { font-size: 12px; }
}

#autoPair, #accountDetails, #forgetPair, #pairSteps { margin-top: 18px; }
#pairSteps summary, #accountDetails summary { cursor: pointer; color: #b6d6ff; }
#pairNow { white-space: normal; width: 100%; }
#ps5Pin { font-size: 1.25rem; letter-spacing: 3px; }
#pairInfo { margin-top: 16px; }
#ps5Controls .console-actions button { white-space: normal; }
#ps5Notice:not(:empty) { position: sticky; top: 8px; z-index: 1; background: #152b42; padding: 12px; border-radius: 10px; }

#sonyStatus { margin-top: 12px; }
#sonyLogin:not([href]) { opacity: .6; cursor: default; }
#accountDetails { padding-top: 18px; border-top: 1px solid var(--line); }
#accountDetails .console-actions { margin-top: 10px; }
#accountDetails .form-grid label { grid-column: 1/-1; }

#manualAccountForm { align-items: end; }
#accountDetails #manualAccountForm label { grid-column: auto; }
)PANDA";
const char ASSET_JS[] PROGMEM = R"PANDA('use strict';
const $=id=>document.getElementById(id);
const labels={demo:'Simulácia',shelly1:'Shelly Gen1',shelly2:'Shelly Gen2+',tasmota:'Tasmota',tuya:'Tuya / Smart Life',home_assistant:'Home Assistant',homey:'Homey Pro',bridge:'p5plug Hub',matter:'Matter'};
const helps={demo:'Virtuálna zásuvka na testovanie bez hardvéru.',shelly1:'Staršie zariadenia Shelly, typicky kanál 0.',shelly2:'Shelly Plus / Pro / Gen3 a novšie s RPC, typicky kanál 0.',tasmota:'Zariadenie s Tasmota firmvérom, prvý kanál je 1.',tuya:'Lokálne Wi-Fi zariadenie. Potrebuješ IP, Local Key, Device ID, verziu protokolu a DPS (obvykle 1).',home_assistant:'IP:8123, dlhodobý prístupový token a entita switch.nazov.',homey:'Lokálne IP Homey Pro, ID zariadenia a API kľúč s oprávnením ovládania.',bridge:'IP:8080 druhého p5plug hubu, jeho heslo a interné ID zásuvky.',matter:'Lokálny Matter kontrolér. Zásuvku najskôr spáruj (nový kód Multi-Admin z Google Home alebo BLE).'};
let devices=[], states=new Map(), busy=new Set(), refreshing=false, supported=[], platform='';
async function api(path,method='GET',body){
  const init={method,headers:{'X-Panda-Request':'1'},cache:'no-store'};
  if(body!==undefined){init.headers['Content-Type']='application/json';init.body=JSON.stringify(body);}
  const response=await fetch(path,init); let v;
  try{v=await response.json();}catch{throw new Error('Hub nevrátil platný JSON.');}
  if(response.status===401&&path!=='/api/login')showLogin();
  if(!response.ok){const e=new Error(v.error||'Chyba hubu');e.state=v;throw e;}return v;
}
function notice(message=''){const el=$('notice');el.textContent=message;el.hidden=!message;}
function count(){let on=0,off=0;for(const d of devices){const s=states.get(d.id);if(s?.online && s.on===true)on++;else if(s?.online && s.on===false)off++;}$('total').textContent=devices.length;$('onCount').textContent=on;$('offCount').textContent=off;$('unknownCount').textContent=devices.length-on-off;}
function type(s){return s?.online?(s.on?'on':'off'):'unknown';}
function render(){
  count();const root=$('grid');root.replaceChildren();let visible=0; const f=$('filter').value;
  for(const d of devices){
    const s=states.get(d.id),t=type(s),pending=busy.has(d.id);
    if(f!=='all'&&f!==t)continue;visible++;
    const card=$('cardTemplate').content.firstElementChild.cloneNode(true),q=x=>card.querySelector(x);
    card.classList.toggle('active',t==='on');card.classList.toggle('offline',t==='unknown');
    q('.name').textContent=d.name;q('.name').title=d.name;q('.room').textContent=d.room||'Bez miestnosti';
    q('.status').textContent=pending?'Čaká sa':t==='on'?'Zapnuté':t==='off'?'Vypnuté':'Neznámy stav';
    q('.provider').textContent=labels[d.provider]||d.provider;
    q('.power').textContent=Number.isFinite(s?.watts)?s.watts.toFixed(1)+' W':d.provider==='demo'?'TEST':'— W';
    q('.powerText').textContent=t==='on'?'Zapnuté':t==='off'?'Vypnuté':'Neoverené';
    const toggle=q('.toggle');toggle.setAttribute('aria-checked',String(t==='on'));toggle.setAttribute('aria-label',(t==='on'?'Vypnúť ':'Zapnúť ')+d.name);toggle.disabled=pending||t==='unknown';toggle.onclick=()=>setState(d,!s.on);
    q('.check').disabled=pending;q('.check').onclick=()=>check(d,true);
    q('.copy-id').onclick=()=>prompt('Interné ID zásuvky (pre API alebo bridge):',d.id);
    q('.remove').disabled=pending;q('.remove').onclick=()=>remove(d);
    q('.device-error').textContent=s?.error||'';q('.device-error').hidden=!s?.error;
    card.id='device-'+d.id;root.appendChild(card);
  }
  $('empty').hidden=devices.length!==0;
  if(devices.length&&!visible){const p=document.createElement('p');p.textContent='Žiadna zásuvka nezodpovedá filtru.';root.append(p);}
}
async function check(d,paint=false){
  if(busy.has(d.id))return;busy.add(d.id);if(paint)render();
  try{states.set(d.id,await api('/api/devices/'+d.id+'/state'));}
  catch(e){states.set(d.id,{online:false,on:null,error:e.message});}
  finally{busy.delete(d.id);if(paint)render();}
}
async function refresh(){
  if(refreshing)return;refreshing=true;$('refresh').disabled=true;
  try{
    devices=await api('/api/devices');render();notice();
    // Serial requests keep MCU memory/connection usage low; bounded batches on Linux.
    const n=(platform.includes('ESP32')||platform.includes('Pico'))?1:4;
    for(let i=0;i<devices.length;i+=n){await Promise.all(devices.slice(i,i+n).map(d=>check(d)));render();}
    $('lastUpdate').textContent='Naposledy overené '+new Date().toLocaleTimeString('sk-SK',{hour:'2-digit',minute:'2-digit',second:'2-digit'});
  }catch(e){notice(e.message);}
  finally{refreshing=false;$('refresh').disabled=false;}
}
async function setState(d,on){
  if(busy.has(d.id))return;busy.add(d.id);render();notice();
  try{states.set(d.id,await api('/api/devices/'+d.id+'/state','POST',{on}));}
  catch(e){states.set(d.id,e.state?.online?e.state:{online:false,on:null,error:e.message});notice(d.name+': '+e.message);}
  finally{busy.delete(d.id);render();}
}
async function remove(d){
  if(!confirm('Odstrániť '+d.name+' zo zoznamu? Stav samotnej zásuvky sa nezmení.'))return;
  try{await api('/api/devices/'+d.id,'DELETE');devices=devices.filter(x=>x.id!==d.id);states.delete(d.id);render();}catch(e){notice(e.message);}
}
function syncFields(){
  const p=$('provider').value;$('providerHelp').textContent=helps[p]||'';
  document.querySelectorAll('.field').forEach(label=>{const show=label.dataset.for.split(' ').includes(p);label.hidden=!show;for(const input of label.querySelectorAll('input,select,button'))input.disabled=!show;});
  const ch=$('deviceForm').elements.channel;ch.value=['tasmota','tuya'].includes(p)?1:0;ch.min=ch.value;ch.max=p==='tuya'?255:31;
  const id=$('deviceForm').elements.device_id;id.placeholder=p==='home_assistant'?'switch.zasuvka':p==='bridge'?'Interné ID z druhého hubu':'Device ID';
  if(p==='matter')loadMatterOutlets();
  const version=$('deviceForm').elements.version;for(const opt of version.options)opt.disabled=platform.includes('ESP32')&&p==='tuya'&&!['3.4','3.5'].includes(opt.value);if(version.selectedOptions[0]?.disabled)version.value='3.4';
}
function openDialog(){$('deviceForm').reset();$('formError').hidden=true;syncFields();$('dialog').showModal();}
$('provider').addEventListener('change',syncFields);$('add').onclick=$('emptyAdd').onclick=openDialog;
$('close').onclick=$('cancel').onclick=()=>$('dialog').close();
$('filter').onchange=render;$('refresh').onclick=()=>{refreshConsole();refresh();};
$('deviceForm').addEventListener('submit',async e=>{
  e.preventDefault();const d=Object.fromEntries(new FormData(e.target));if(d.channel!==undefined)d.channel=Number(d.channel);if(d.provider==='matter'){const [node,ep]=(d.matter_outlet||'').split('/');d.node_id=node;d.endpoint_id=Number(ep);delete d.matter_outlet;}$('save').disabled=true;$('formError').hidden=true;
  try{const item=await api('/api/devices','POST',d);$('dialog').close();devices.push(item);render();await check(item,true);}
  catch(err){$('formError').textContent=err.message;$('formError').hidden=false;}finally{$('save').disabled=false;}
});
let pairing=false;
async function loadMatterOutlets(){
  const select=$('matterOutlet'),status=$('matterListStatus');
  select.replaceChildren();select.disabled=true;status.textContent='Načítavam Matter zásuvky…';
  try{
    const result=await api('/api/matter/outlets');
    for(const device of result.outlets||[]){
      const option=document.createElement('option');option.value=device.node_id+'/'+device.endpoint_id;option.textContent=device.name+' ('+option.value+(device.available?'':', offline')+')';select.append(option);
    }
    status.textContent=select.options.length?'':'Bez zásuviek. Použi párovanie Matter.';
  }catch(e){status.textContent=e.message;}
  finally{select.disabled=$('provider').value!=='matter';}
}
$('matterReload').onclick=loadMatterOutlets;
$('matterPair').onclick=()=>{
  if(pairing)return;
  $('matterForm').reset();$('matterPairStatus').textContent='';$('matterMode').onchange();$('dialog').close();$('matterDialog').showModal();
};
$('matterMode').onchange=()=>{
  const ble=$('matterMode').value==='false';
  for(const id of ['matterWifi','matterPassword']){const el=$(id);el.hidden=!ble;el.querySelector('input').disabled=!ble;}
};
function closeMatter(){if(pairing)return;$('matterDialog').close();$('dialog').showModal();loadMatterOutlets();}
$('matterClose').onclick=$('matterCancel').onclick=closeMatter;
$('matterDialog').addEventListener('cancel',e=>{e.preventDefault();closeMatter();});
$('matterForm').addEventListener('submit',async e=>{
  e.preventDefault();if(pairing)return;
  const data=Object.fromEntries(new FormData(e.target));data.network_only=data.network_only==='true';pairing=true;
  $('matterSubmit').disabled=$('matterCancel').disabled=$('matterClose').disabled=true;
  $('matterPairStatus').textContent='Párujem zariadenie. Môže to trvať niekoľko minút.';
  try{const result=await api('/api/matter/commission','POST',data);$('matterPairStatus').textContent='Spárované zariadenie '+result.node_id+'. Zavri okno a vyber zásuvku.';$('matterForm').reset();$('matterMode').onchange();}
  catch(err){$('matterPairStatus').textContent=err.message;}
  finally{pairing=false;$('matterSubmit').disabled=$('matterCancel').disabled=$('matterClose').disabled=false;}
});
let consoleStatus=null, consoleLoading=false, consoleBusy=false;
const consoleButtons=[...document.querySelectorAll('[data-action]')];
function displayValue(value){
  if(typeof value==='string'||typeof value==='number')return String(value)||'—';
  if(value&&typeof value==='object')return displayValue(value.line||value.result||value.text||value.error||value.op);
  return '—';
}
function consoleNotice(message=''){
  const node=$('consoleNotice');node.textContent=message;node.hidden=!message;
}
function renderConsole(){
  const s=consoleStatus||{};
  $('consoleTitle').textContent=s.console_kind||'PlayStation';
  $('overviewTitle').textContent=$('consoleTitle').textContent;
  $('consoleState').textContent=s.available?'PS Reactor pripojený · '+(s.state||'API online'):s.enabled?(s.error||'PS Reactor nedostupný'):'PS Reactor nie je nastavený.';
  const hid=s.hid||{};
  $('hidControls').hidden=!hid.enabled;
  if(!s.available&&hid.enabled)$('consoleState').textContent=hid.available?'USB klávesnica pripravená':'USB klávesnica nedostupná';
  if(s.bt_status&&s.bt_status!=='ready'){
    const labels={working:'Bluetooth: prebieha',page_sent:'Bluetooth: požiadavka odoslaná',error:'Bluetooth: chyba',restore_failed:'Bluetooth: skontrolovať adaptér',unavailable:'Bluetooth: nedostupný'};
    $('consoleState').textContent+=' · '+(labels[s.bt_status]||'Bluetooth');
  }
  if(!ps5Status)$('overviewState').textContent=$('consoleState').textContent;
  $('consoleInfo').hidden=!s.available;
  $('reactorVersion').textContent=displayValue(s.version);
  $('autoPass').textContent=s.auto_pass===true?'Zapnutý':s.auto_pass===false?'Pozastavený':'—';
  $('reactorHolder').textContent=displayValue(s.holder||s.running);
  $('reactorResult').textContent=displayValue(s.last_result||s.last_power);
  const a=$('reactorLink');a.hidden=true;
  try{const u=new URL(s.web_url);if(['http:','https:'].includes(u.protocol)&&!u.username&&!u.password){a.href=u.href;a.hidden=false;}}catch{}
  const list=$('pluginList');list.replaceChildren();
  for(const p of s.plugins||[]){
    const item=document.createElement('span');item.className='plugin-chip';item.textContent=[p.name,p.version,p.state|| (p.running?'Beží':'')].filter(Boolean).join(' · ')||'Plugin';list.append(item);
  }
  $('consolePlugins').hidden=!s.available||!list.childElementCount;
  for(const b of consoleButtons){
    const action=b.dataset.action, bt=action==='bt_wake';
    const key=action==='recovery_key'||action==='hid_macro';
    b.hidden=(bt&&!s.bt_waker)||(action==='recovery_key'&&!hid.recovery_key)||(!bt&&!key&&!s.enabled);
    if(action==='recovery_key'&&hid.recovery_key)b.textContent='Odoslať kláves obnovy ('+hid.recovery_key.toUpperCase()+')';
    b.disabled=consoleBusy||consoleLoading||(bt?!s.bt_waker||['working','unavailable','restore_failed'].includes(s.bt_status):key?!hid.available||hid.busy:!s.available)||(action==='auto_on'&&s.auto_pass===true)||(action==='auto_off'&&s.auto_pass===false);
  }
}
async function refreshConsole(){
  if(consoleLoading||consoleBusy)return;
  consoleLoading=true;
  try{consoleStatus=await api('/api/console');}
  catch(e){consoleStatus={...consoleStatus,available:false,enabled:true,hid:{...consoleStatus?.hid,available:false},bt_waker:false,error:e.message};}
  finally{consoleLoading=false;renderConsole();}
  if(ps5Status&&!$('ps5Controls').disabled){
    try{showPS5(await api('/api/ps5'));}catch(e){$('ps5Notice').textContent=e.message;}
  }
}
async function consoleAction(action){
  if(consoleBusy||consoleLoading)return;
  const prompts={recovery_key:'Odoslať nastavený kláves obnovy? Over, že konzola zobrazuje správnu obrazovku.',hid_macro:'Odoslať vybraný kláves do konzoly?',rest:'Prepnúť konzolu do režimu odpočinku?',restart:'Reštartovať konzolu?',auto_on:'Povoliť automatické spúšťanie nakonfigurovaných pluginov Reactor?',stop_pass:'Zastaviť prebiehajúci pass?'};
  if(prompts[action]&&!confirm(prompts[action]))return;
  consoleBusy=true;renderConsole();consoleNotice('Odosielam požiadavku…');
  try{
    const body=action==='hid_macro'?{action,steps:[{key:$('hidKey').value}]}:{action};
    await api('/api/console/action','POST',body);
    consoleNotice(action==='recovery_key'||action==='hid_macro'?'Požiadavka na kláves odoslaná. Výsledok over na konzole.':'Požiadavka prijatá. Skutočný výsledok over v stave Reactor.');
  }
  catch(e){consoleNotice(e.message);}
  finally{consoleBusy=false;renderConsole();await refreshConsole();}
}
for(const b of consoleButtons)b.onclick=()=>consoleAction(b.dataset.action);
let ps5Status;
function showPS5(status){
  ps5Status=status;
  $('ps5State').textContent=[status.ip||'Zadaj adresu PS5',status.paired?'Spárovaná':'Čaká na párovanie',
    status.connected?'Ovládač pripojený':status.ready?'Ovládač odpojený':'Klient Chiaki sa pripravuje'].join(' · ');
  $('overviewState').textContent=$('ps5State').textContent;
  renderPairing();
  $('ps5Payload').querySelector('button').disabled=!status.ip;
  $('ps5Pad').hidden=!status.connected;
  for(const b of document.querySelectorAll('[data-ps5]')){
    b.disabled=b.dataset.ps5==='stop'?!status.connected:!status.paired||!status.ready||status.connected;
  }
}
async function ps5Action(body,file){
  const controls=$('ps5Controls'),notice=$('ps5Notice');
  if(controls.disabled)return false;
  controls.disabled=true;
  notice.textContent=({auto_pair:'Získavam PIN a párujem PS5…',activate_pair:'Aktivujem účet a párujem PS5…',get_pin:'Čítam PIN z PS5…',activate:'Kontrolujem účet na PS5…'})[body?.action]||'Čakám na odpoveď…';
  try{
    if(file){
      const response=await fetch('/api/ps5/payload',{method:'POST',headers:{'X-Panda-Request':'1','Content-Type':'application/octet-stream'},body:file});
      if(response.status===401)showLogin();
      const result=await response.json();
      if(!response.ok)throw new Error(result.error);
      notice.textContent='Odoslané: '+result.bytes_sent+' B. Spustenie over na PS5.';
      $('ps5File').value='';
    }else{
      showPS5(await api('/api/ps5','POST',body));
      notice.textContent=({save:'Adresa uložená.',pair:'PS5 spárovaná.',auto_pair:'PS5 spárovaná.',activate_pair:'Účet aktivovaný a PS5 spárovaná.',activate:'Účet na PS5 je aktivovaný.',get_pin:'PIN načítaný. Do 110 sekúnd vyber Spárovať získaným PIN-om.',pair_pin:'PS5 spárovaná.',forget:'Párovanie odstránené z hubu.',sony_link:'Účet Sony je prepojený.',sony_unlink:'Účet Sony bol odpojený.',manual_link:'PSN ID je uložené.',manual_unlink:'Ručne zadané ID bolo odpojené.',wake:'Požiadavka na prebudenie odoslaná.',connect:'Ovládač pripojený.',stop:'Ovládač odpojený.',tap:'Tlačidlo odoslané.'})[body.action];
    }
    return true;
  }catch(e){
    notice.textContent=e.message;
    try{showPS5(await api('/api/ps5'));}catch{}
    return false;
  }finally{controls.disabled=false;}
}
$('ps5Settings').onsubmit=e=>{
  e.preventDefault();
  if((ps5Status.paired||ps5Status.sony_linked||ps5Status.manual_linked)&&ps5Status.ip!==$('ps5Ip').value&&!confirm('Zmena IP odstráni uložené párovanie a prepojenie účtu. Pokračovať?'))return;
  ps5Action({action:'save',ip:$('ps5Ip').value});
};
let offlineAccount=false,automaticPair=true;
function renderPairing(){
  const status=ps5Status;
  const allowed=status.ready&&status.ip&&!status.connected;
  const automatic=automaticPair;
  for(const [id,selected] of Object.entries({activated:!offlineAccount,offline:offlineAccount,automatic,manual:!automatic})){
    $(id).setAttribute('aria-pressed',String(selected));
    $(id).classList.toggle('primary',selected);
    $(id).classList.toggle('secondary',!selected);
  }
  $('autoPair').hidden=!automatic;
  $('ps5Pair').hidden=automatic||offlineAccount;
  $('sonyForget').hidden=!status.sony_linked&&!status.manual_linked;
  if($('sonyForm').hidden&&$('manualAccountForm').hidden){
    $('sonyStatus').textContent=status.sony_linked?'Účet prepojený cez Sony.':
      status.manual_linked?'Účet prepojený ručne cez PSN ID.':'Prihlás sa cez Sony alebo zadaj ID účtu ručne.';
  }
  $('pairNow').textContent=offlineAccount?'Aktivovať a spárovať jedným kliknutím':status.paired?'Znova spárovať jedným kliknutím':'Spárovať jedným kliknutím';
  $('pairNow').disabled=!allowed||!status.pin_elf||(offlineAccount&&!status.activate_elf);
  $('activateAccount').disabled=!allowed||!status.activate_elf;
  $('getPin').disabled=!allowed||!status.pin_elf;
  $('pairPin').disabled=!allowed||!status.pin_ready;
  $('ps5Pair').querySelector('button').disabled=!allowed||!(status.manual_linked||status.sony_linked);
  $('forgetPair').hidden=!status.paired;
  $('forgetPair').disabled=status.connected;
  $('pairInfo').textContent=status.connected?'Pred párovaním odpoj ovládač.':
    !automatic&&offlineAccount?'Pre offline aktiváciu vyber automatické párovanie.':
    !automatic?'Na PS5 otvor Nastavenia → Systém → Remote Play → Spárovať zariadenie. Prepoj účet PSN a zadaj kód z obrazovky.':
    !status.pin_elf?'Na hube chýba rp-get-pin.elf. Použi ručné párovanie.':
    offlineAccount?'Zapni ELF loader a FTP. Existujúci účet zostane zachovaný. Ak účet nemá ID, prepoj ho nižšie.':
    'Zapni PS5 a ELF loader na porte 9021. p5plug načíta účet a PIN z konzoly.';
}
async function prepareSonyLogin(){
  try{
    const result=await api('/api/ps5/sony/login-url');
    const url=new URL(result.url);
    if(url.origin!=='https://auth.api.sonyentertainmentnetwork.com')throw new Error('Neplatná adresa Sony.');
    $('sonyLogin').href=url.href;
  }catch(e){
    $('sonyLogin').title=e.message;
    $('sonyLogin').setAttribute('aria-disabled','true');
  }
}
$('sonyLogin').onclick=event=>{
  if(!$('sonyLogin').hasAttribute('href')||$('ps5Controls').disabled){
    event.preventDefault();
    if($('sonyLogin').title)$('ps5Notice').textContent=$('sonyLogin').title;
    return;
  }
  $('manualAccountForm').hidden=true;
  $('manualAccount').setAttribute('aria-expanded','false');
  $('sonyForm').hidden=false;
  $('sonyStatus').textContent='Po prihlásení skopíruj celú adresu stránky redirect z prehliadača a vlož ju sem.';
};
$('sonyForm').onsubmit=async event=>{
  event.preventDefault();
  const url=$('sonyUrl').value.trim();
  $('sonyUrl').value='';
  if(await ps5Action({action:'sony_link',redirect_url:url})){
    $('sonyForm').hidden=true;
    $('ps5Account').value='';
    renderPairing();
  }else{
    $('sonyStatus').textContent=$('ps5Notice').textContent;
  }
};
$('manualAccount').onclick=()=>{
  $('sonyForm').hidden=true;
  $('sonyUrl').value='';
  $('manualAccountForm').hidden=false;
  $('manualAccount').setAttribute('aria-expanded','true');
  $('sonyStatus').textContent='Zadaj číselné ID účtu PSN alebo jeho 8-bajtový formát Base64.';
  $('ps5Account').focus();
};
$('manualAccountForm').onsubmit=async event=>{
  event.preventDefault();
  if(await ps5Action({action:'manual_link',account:$('ps5Account').value.trim()})){
    $('ps5Account').value='';
    $('manualAccountForm').hidden=true;
    $('manualAccount').setAttribute('aria-expanded','false');
    renderPairing();
  }else{
    $('sonyStatus').textContent=$('ps5Notice').textContent;
  }
};
$('sonyForget').onclick=()=>ps5Action({action:ps5Status.manual_linked?'manual_unlink':'sony_unlink'});
$('activated').onclick=()=>{offlineAccount=false;renderPairing();};
$('offline').onclick=()=>{offlineAccount=true;renderPairing();};
$('automatic').onclick=()=>{automaticPair=true;renderPairing();};
$('manual').onclick=()=>{automaticPair=false;renderPairing();};
function activatePair(action){
  if(confirm('Aktivovať účet aktuálneho používateľa na PS5?'))ps5Action({action});
}
$('pairNow').onclick=()=>offlineAccount?activatePair('activate_pair'):ps5Action({action:'auto_pair'});
$('activateAccount').onclick=()=>activatePair('activate');
$('getPin').onclick=()=>ps5Action({action:'get_pin'});
$('pairPin').onclick=()=>ps5Action({action:'pair_pin'});
$('forgetPair').onclick=()=>{if(confirm('Odstrániť párovanie z p5plug?'))ps5Action({action:'forget'});};
$('ps5Pair').onsubmit=e=>{
  e.preventDefault();
  ps5Action({action:'pair',pin:$('ps5Pin').value.replace(/\s/g,'')});
  $('ps5Pin').value='';
};
$('ps5Payload').onsubmit=e=>{
  e.preventDefault();
  const file=$('ps5File').files[0];
  if(!/\.(elf|bin)$/i.test(file.name)||file.size>16777216||!file.size){
    $('ps5Notice').textContent='Vyber súbor .elf alebo .bin do 16 MiB.';
    return;
  }
  if(confirm('Odoslať '+file.name+' na '+ps5Status.ip+'?'))ps5Action(null,file);
};
for(const b of document.querySelectorAll('[data-ps5]'))b.onclick=()=>ps5Action({action:b.dataset.ps5});
for(const [button,label] of Object.entries({ps:'PS',up:'↑',down:'↓',left:'←',right:'→',cross:'✕',circle:'○',triangle:'△',square:'□',options:'Options',share:'Create',l1:'L1',r1:'R1'})){
  const b=document.createElement('button');
  b.className='button secondary';
  b.textContent=label;
  b.onclick=()=>ps5Action({action:'tap',button});
  $('ps5Buttons').append(b);
}
async function start(){
  $('add').disabled=$('emptyAdd').disabled=true;
  try{const info=await api('/api/info');supported=info.providers;platform=info.platform;
    $('loginPage').hidden=true;
    document.querySelector('.shell').hidden=false;
    $('logout').hidden=!info.login;
    if(info.ps5){showPS5(info.ps5);$('ps5Ip').value=info.ps5.ip;prepareSonyLogin();}
    for(const id of ['remoteplay','payloads'])document.querySelector('[data-tab='+id+']').hidden=!info.ps5;
    $('overviewRemote').hidden=$('overviewPayload').hidden=!info.ps5;
    selectPage();
    $('hubName').textContent='Hub online';$('hubPlatform').textContent=platform;document.querySelector('.led').classList.add('online');for(const p of supported){const o=document.createElement('option');o.value=p;o.textContent=labels[p]||p;$('provider').append(o);}$('provider').value=supported.includes('tuya')?'tuya':supported[0];$('add').disabled=$('emptyAdd').disabled=false;await refreshConsole();await refresh();}
  catch(e){if($('loginPage').hidden){document.querySelector('.shell').hidden=false;$('hubName').textContent='Hub nedostupný';notice(e.message);}}
}
const tabs=[...document.querySelectorAll('[data-tab]')];
function selectPage(){
  const tab=tabs.find(item=>!item.hidden&&item.hash===location.hash)||tabs[0];
  const id=tab.dataset.tab;
  for(const item of tabs){
    item.classList.toggle('selected',item===tab);
    if(item===tab)item.setAttribute('aria-current','page');
    else item.removeAttribute('aria-current');
  }
  for(const panel of document.querySelectorAll('[data-page]'))panel.hidden=panel.id!==id;
  $('ps5').hidden=!['remoteplay','payloads'].includes(id);
  $('pageTitle').textContent=tab.textContent;
  $('add').hidden=id!=='devices';
  window.scrollTo(0,0);
}
window.addEventListener('hashchange',selectPage);
function showLogin(){
  document.querySelector('.shell').hidden=true;
  $('loginPage').hidden=false;
  $('loginForm').elements.password.focus();
}
$('loginForm').onsubmit=async event=>{
  event.preventDefault();
  const form=event.target,button=form.querySelector('button');
  button.disabled=true;
  $('loginError').textContent='';
  try{
    await api('/api/login','POST',Object.fromEntries(new FormData(form)));
    location.reload();
  }catch(error){
    $('loginError').textContent=error.message;
    form.elements.password.value='';
    form.elements.password.focus();
  }finally{button.disabled=false;}
};
$('logout').onclick=async()=>{
  try{
    await api('/api/logout','POST',{});
    location.replace('/');
  }catch(error){notice(error.message);}
};
start();setInterval(()=>{if(!document.querySelector('.shell').hidden&&!document.hidden&&!$('dialog').open&&!refreshing&&!busy.size)refreshConsole();},10000);setInterval(()=>{if(!document.querySelector('.shell').hidden&&!document.hidden&&!$('dialog').open&&!busy.size)refresh();},20000);
)PANDA";
