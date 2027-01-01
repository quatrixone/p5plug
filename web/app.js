'use strict';
const $=id=>document.getElementById(id);
const labels={demo:'Simulácia',shelly1:'Shelly Gen1',shelly2:'Shelly Gen2+',tasmota:'Tasmota',tuya:'Tuya / Smart Life',home_assistant:'Home Assistant',homey:'Homey Pro',bridge:'p5plug Hub'};
const helps={demo:'Virtuálna zásuvka na testovanie bez hardvéru.',shelly1:'Staršie zariadenia Shelly, typicky kanál 0.',shelly2:'Shelly Plus / Pro / Gen3 a novšie s RPC, typicky kanál 0.',tasmota:'Zariadenie s Tasmota firmvérom, prvý kanál je 1.',tuya:'Lokálne Wi-Fi zariadenie. Potrebuješ IP, Local Key, Device ID, verziu protokolu a DPS (obvykle 1).',home_assistant:'IP:8123, dlhodobý prístupový token a entita switch.nazov.',homey:'Lokálne IP Homey Pro, ID zariadenia a API kľúč s oprávnením ovládania.',bridge:'IP:8080 druhého p5plug hubu, jeho heslo a interné ID zásuvky.'};
let devices=[], states=new Map(), busy=new Set(), refreshing=false, supported=[], platform='';
async function api(path,method='GET',body){
  const init={method,headers:{'X-Panda-Request':'1'},cache:'no-store'};
  if(body!==undefined){init.headers['Content-Type']='application/json';init.body=JSON.stringify(body);}
  const response=await fetch(path,init); let v;
  try{v=await response.json();}catch{throw new Error('Hub nevrátil platný JSON.');}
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
    // Serial requests keep ESP32 memory/connection usage low; bounded batches on Linux.
    const n=platform.includes('ESP32')?1:4;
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
  document.querySelectorAll('.field').forEach(label=>{const show=label.dataset.for.split(' ').includes(p);label.hidden=!show;for(const input of label.querySelectorAll('input,select'))input.disabled=!show;});
  const ch=$('deviceForm').elements.channel;ch.value=['tasmota','tuya'].includes(p)?1:0;ch.min=ch.value;ch.max=p==='tuya'?255:31;
  const id=$('deviceForm').elements.device_id;id.placeholder=p==='home_assistant'?'switch.zasuvka':p==='bridge'?'Interné ID z druhého hubu':'Device ID';
  const version=$('deviceForm').elements.version;for(const opt of version.options)opt.disabled=platform.includes('ESP32')&&p==='tuya'&&!['3.4','3.5'].includes(opt.value);if(version.selectedOptions[0]?.disabled)version.value='3.4';
}
function openDialog(){$('deviceForm').reset();$('formError').hidden=true;syncFields();$('dialog').showModal();}
$('provider').addEventListener('change',syncFields);$('add').onclick=$('emptyAdd').onclick=openDialog;
$('close').onclick=$('cancel').onclick=()=>$('dialog').close();
$('filter').onchange=render;$('refresh').onclick=refresh;
$('deviceForm').addEventListener('submit',async e=>{
  e.preventDefault();const d=Object.fromEntries(new FormData(e.target));if(d.channel!==undefined)d.channel=Number(d.channel);$('save').disabled=true;$('formError').hidden=true;
  try{const item=await api('/api/devices','POST',d);$('dialog').close();devices.push(item);render();await check(item,true);}
  catch(err){$('formError').textContent=err.message;$('formError').hidden=false;}finally{$('save').disabled=false;}
});
async function start(){
  $('add').disabled=$('emptyAdd').disabled=true;
  try{const info=await api('/api/info');supported=info.providers;platform=info.platform;$('hubName').textContent='Hub online';$('hubPlatform').textContent=platform;document.querySelector('.led').classList.add('online');for(const p of supported){const o=document.createElement('option');o.value=p;o.textContent=labels[p]||p;$('provider').append(o);}$('provider').value=supported.includes('tuya')?'tuya':supported[0];$('add').disabled=$('emptyAdd').disabled=false;await refresh();}
  catch(e){$('hubName').textContent='Hub nedostupný';notice(e.message);}
}
start();setInterval(()=>{if(!document.hidden&&!$('dialog').open&&!busy.size)refresh();},20000);
