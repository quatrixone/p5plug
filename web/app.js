'use strict';
const $=id=>document.getElementById(id);
const labels={demo:'Simulation',shelly1:'Shelly Gen1',shelly2:'Shelly Gen2+',tasmota:'Tasmota',tuya:'Tuya / Smart Life',home_assistant:'Home Assistant',homey:'Homey Pro',bridge:'p5plug Hub',matter:'Matter'};
const helps={demo:'Virtual plug for testing without hardware.',shelly1:'Older Shelly devices, usually channel 0.',shelly2:'Shelly Plus / Pro / Gen3 and later with RPC, usually channel 0.',tasmota:'For Tasmota devices, the first channel is 1.',tuya:'Local Wi-Fi device. Enter the IP, local key, device ID, protocol version and DPS (usually 1).',home_assistant:'IP:8123, long-lived access token and entity ID such as switch.name.',homey:'Local Homey Pro IP, device ID and API key with control permissions.',bridge:'IP:8080 of another p5plug hub, its password and the internal plug ID.',matter:'Pair the plug with the local Matter controller first using a Google Home Multi-Admin code or BLE.'};
let devices=[], states=new Map(), busy=new Set(), refreshing=false, supported=[], platform='';
async function api(path,method='GET',body){
  const init={method,headers:{'X-Panda-Request':'1'},cache:'no-store'};
  if(body!==undefined){init.headers['Content-Type']='application/json';init.body=JSON.stringify(body);}
  const response=await fetch(path,init); let v;
  try{v=await response.json();}catch{throw new Error('The hub returned invalid JSON.');}
  if(response.status===401&&path!=='/api/login')showLogin();
  if(!response.ok){const e=new Error(v.error||'Hub error');e.state=v;throw e;}return v;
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
    q('.name').textContent=d.name;q('.name').title=d.name;q('.room').textContent=d.room||'No room';
    q('.status').textContent=pending?'Pending':t==='on'?'On':t==='off'?'Off':'Unknown state';
    q('.provider').textContent=labels[d.provider]||d.provider;
    q('.power').textContent=Number.isFinite(s?.watts)?s.watts.toFixed(1)+' W':d.provider==='demo'?'TEST':'— W';
    q('.powerText').textContent=t==='on'?'On':t==='off'?'Off':'Unconfirmed';
    const toggle=q('.toggle');toggle.setAttribute('aria-checked',String(t==='on'));toggle.setAttribute('aria-label',(t==='on'?'Turn off ':'Turn on ')+d.name);toggle.disabled=pending||t==='unknown';toggle.onclick=()=>setState(d,!s.on);
    q('.check').disabled=pending;q('.check').onclick=()=>check(d,true);
    q('.copy-id').onclick=()=>prompt('Internal plug ID for API or bridge:',d.id);
    q('.remove').disabled=pending;q('.remove').onclick=()=>remove(d);
    q('.device-error').textContent=s?.error||'';q('.device-error').hidden=!s?.error;
    card.id='device-'+d.id;root.appendChild(card);
  }
  $('empty').hidden=devices.length!==0;
  if(devices.length&&!visible){const p=document.createElement('p');p.textContent='No plugs match the filter.';root.append(p);}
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
    $('lastUpdate').textContent='Last checked '+new Date().toLocaleTimeString('en-US',{hour:'2-digit',minute:'2-digit',second:'2-digit'});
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
  if(!confirm('Remove '+d.name+' from the list? The plug will stay in its current state.'))return;
  try{await api('/api/devices/'+d.id,'DELETE');devices=devices.filter(x=>x.id!==d.id);states.delete(d.id);render();}catch(e){notice(e.message);}
}
function syncFields(){
  const p=$('provider').value;$('providerHelp').textContent=helps[p]||'';
  document.querySelectorAll('.field').forEach(label=>{const show=label.dataset.for.split(' ').includes(p);label.hidden=!show;for(const input of label.querySelectorAll('input,select,button'))input.disabled=!show;});
  const ch=$('deviceForm').elements.channel;ch.value=['tasmota','tuya'].includes(p)?1:0;ch.min=ch.value;ch.max=p==='tuya'?255:31;
  const id=$('deviceForm').elements.device_id;id.placeholder=p==='home_assistant'?'switch.zasuvka':p==='bridge'?'Internal ID from the other hub':'Device ID';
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
  select.replaceChildren();select.disabled=true;status.textContent='Loading Matter plugs…';
  try{
    const result=await api('/api/matter/outlets');
    for(const device of result.outlets||[]){
      const option=document.createElement('option');option.value=device.node_id+'/'+device.endpoint_id;option.textContent=device.name+' ('+option.value+(device.available?'':', offline')+')';select.append(option);
    }
    status.textContent=select.options.length?'':'No plugs found. Pair a Matter plug first.';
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
  $('matterPairStatus').textContent='Pairing device. This may take a few minutes.';
  try{const result=await api('/api/matter/commission','POST',data);$('matterPairStatus').textContent='Paired device '+result.node_id+'. Close this window and select the plug.';$('matterForm').reset();$('matterMode').onchange();}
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
  $('consoleState').textContent=s.available?'PS Reactor connected · '+(s.state||'API online'):s.enabled?(s.error||'PS Reactor unavailable'):'PS Reactor is not configured.';
  const hid=s.hid||{};
  $('hidControls').hidden=!hid.enabled;
  if(!s.available&&hid.enabled)$('consoleState').textContent=hid.available?'USB keyboard ready':'USB keyboard unavailable';
  if(s.bt_status&&s.bt_status!=='ready'){
    const labels={working:'Bluetooth: working',page_sent:'Bluetooth: request sent',error:'Bluetooth: error',restore_failed:'Bluetooth: check adapter',unavailable:'Bluetooth: unavailable'};
    $('consoleState').textContent+=' · '+(labels[s.bt_status]||'Bluetooth');
  }
  if(!ps5Status)$('overviewState').textContent=$('consoleState').textContent;
  $('consoleInfo').hidden=!s.available;
  $('reactorVersion').textContent=displayValue(s.version);
  $('autoPass').textContent=s.auto_pass===true?'On':s.auto_pass===false?'Paused':'—';
  $('reactorHolder').textContent=displayValue(s.holder||s.running);
  $('reactorResult').textContent=displayValue(s.last_result||s.last_power);
  const a=$('reactorLink');a.hidden=true;
  try{const u=new URL(s.web_url);if(['http:','https:'].includes(u.protocol)&&!u.username&&!u.password){a.href=u.href;a.hidden=false;}}catch{}
  const list=$('pluginList');list.replaceChildren();
  for(const p of s.plugins||[]){
    const item=document.createElement('span');item.className='plugin-chip';item.textContent=[p.name,p.version,p.state|| (p.running?'Running':'')].filter(Boolean).join(' · ')||'Plugin';list.append(item);
  }
  $('consolePlugins').hidden=!s.available||!list.childElementCount;
  for(const b of consoleButtons){
    const action=b.dataset.action, bt=action==='bt_wake';
    const key=action==='recovery_key'||action==='hid_macro';
    b.hidden=(bt&&!s.bt_waker)||(action==='recovery_key'&&!hid.recovery_key)||(!bt&&!key&&!s.enabled);
    if(action==='recovery_key'&&hid.recovery_key)b.textContent='Send recovery key ('+hid.recovery_key.toUpperCase()+')';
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
  const prompts={recovery_key:'Send the configured recovery key? Check the console screen first.',hid_macro:'Send the selected key to the console?',rest:'Put the console in rest mode?',restart:'Restart the console?',auto_on:'Allow Reactor to run configured plugins automatically?',stop_pass:'Stop the current pass?'};
  if(prompts[action]&&!confirm(prompts[action]))return;
  consoleBusy=true;renderConsole();consoleNotice('Sending request…');
  try{
    const body=action==='hid_macro'?{action,steps:[{key:$('hidKey').value}]}:{action};
    await api('/api/console/action','POST',body);
    consoleNotice(action==='recovery_key'||action==='hid_macro'?'Key request sent. Check the console for the result.':'Request accepted. Check Reactor status for the result.');
  }
  catch(e){consoleNotice(e.message);}
  finally{consoleBusy=false;renderConsole();await refreshConsole();}
}
for(const b of consoleButtons)b.onclick=()=>consoleAction(b.dataset.action);
let ps5Status;
function showPS5(status){
  ps5Status=status;
  $('ps5State').textContent=[status.ip||'Enter PS5 address',status.paired?'Paired':'Awaiting pairing',
    status.connected?'Controller connected':status.ready?'Controller disconnected':'Preparing Chiaki client'].join(' · ');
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
  notice.textContent=({auto_pair:'Getting PIN and pairing PS5…',activate_pair:'Activating account and pairing PS5…',get_pin:'Reading PIN from PS5…',activate:'Checking the PS5 account…'})[body?.action]||'Waiting for a response…';
  try{
    if(file){
      const response=await fetch('/api/ps5/payload',{method:'POST',headers:{'X-Panda-Request':'1','Content-Type':'application/octet-stream'},body:file});
      if(response.status===401)showLogin();
      const result=await response.json();
      if(!response.ok)throw new Error(result.error);
      notice.textContent='Sent: '+result.bytes_sent+' B. Check the PS5 to confirm execution.';
      $('ps5File').value='';
    }else{
      showPS5(await api('/api/ps5','POST',body));
      notice.textContent=({save:'Address saved.',pair:'PS5 paired.',auto_pair:'PS5 paired.',activate_pair:'Account activated and PS5 paired.',activate:'The PS5 account is activated.',get_pin:'PIN received. Select Pair with retrieved PIN within 110 seconds.',pair_pin:'PS5 paired.',forget:'Pairing removed from the hub.',sony_link:'Sony account linked.',sony_unlink:'Sony account unlinked.',manual_link:'PSN ID saved.',manual_unlink:'Manual PSN ID unlinked.',wake:'Wake request sent.',connect:'Controller connected.',stop:'Controller disconnected.',tap:'Button sent.'})[body.action];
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
  if((ps5Status.paired||ps5Status.sony_linked||ps5Status.manual_linked)&&ps5Status.ip!==$('ps5Ip').value&&!confirm('Changing the IP will remove the saved pairing and linked account. Continue?'))return;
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
    $('sonyStatus').textContent=status.sony_linked?'Account linked through Sony.':
      status.manual_linked?'Account linked manually using PSN ID.':'Sign in with Sony or enter your account ID manually.';
  }
  $('pairNow').textContent=offlineAccount?'Activate and pair in one click':status.paired?'Pair again in one click':'Pair in one click';
  $('pairNow').disabled=!allowed||!status.pin_elf||(offlineAccount&&!status.activate_elf);
  $('activateAccount').disabled=!allowed||!status.activate_elf;
  $('getPin').disabled=!allowed||!status.pin_elf;
  $('pairPin').disabled=!allowed||!status.pin_ready;
  $('ps5Pair').querySelector('button').disabled=!allowed||!(status.manual_linked||status.sony_linked);
  $('forgetPair').hidden=!status.paired;
  $('forgetPair').disabled=status.connected;
  $('pairInfo').textContent=status.connected?'Disconnect the controller before pairing.':
    !automatic&&offlineAccount?'Choose automatic pairing for offline activation.':
    !automatic?'On PS5, open Settings → System → Remote Play → Link Device. Link your PSN account and enter the code on screen.':
    !status.pin_elf?'The hub is missing rp-get-pin.elf. Use manual pairing.':
    offlineAccount?'Start the ELF loader and FTP. The existing account will be kept. If it has no ID, link one below.':
    'Turn on the PS5 and start the ELF loader on port 9021. p5plug will read the account and PIN from the console.';
}
async function prepareSonyLogin(){
  try{
    const result=await api('/api/ps5/sony/login-url');
    const url=new URL(result.url);
    if(url.origin!=='https://auth.api.sonyentertainmentnetwork.com')throw new Error('Invalid Sony URL.');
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
  $('sonyStatus').textContent='After signing in, copy the full redirect URL from your browser and paste it here.';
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
  $('sonyStatus').textContent='Enter the decimal PSN account ID or its 8-byte Base64 value.';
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
  if(confirm('Activate the current PS5 user account?'))ps5Action({action});
}
$('pairNow').onclick=()=>offlineAccount?activatePair('activate_pair'):ps5Action({action:'auto_pair'});
$('activateAccount').onclick=()=>activatePair('activate');
$('getPin').onclick=()=>ps5Action({action:'get_pin'});
$('pairPin').onclick=()=>ps5Action({action:'pair_pin'});
$('forgetPair').onclick=()=>{if(confirm('Remove pairing from p5plug?'))ps5Action({action:'forget'});};
$('ps5Pair').onsubmit=e=>{
  e.preventDefault();
  ps5Action({action:'pair',pin:$('ps5Pin').value.replace(/\s/g,'')});
  $('ps5Pin').value='';
};
$('ps5Payload').onsubmit=e=>{
  e.preventDefault();
  const file=$('ps5File').files[0];
  if(!/\.(elf|bin)$/i.test(file.name)||file.size>16777216||!file.size){
    $('ps5Notice').textContent='Select an .elf or .bin file up to 16 MiB.';
    return;
  }
  if(confirm('Send '+file.name+' to '+ps5Status.ip+'?'))ps5Action(null,file);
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
  catch(e){if($('loginPage').hidden){document.querySelector('.shell').hidden=false;$('hubName').textContent='Hub unavailable';notice(e.message);}}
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
