#pragma once
// Local-only settings page. Mutations are authenticated and require a
// per-boot nonce from the same-origin JSON endpoint.
namespace locationweb {
static const char page[] = R"HTML(<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Location &amp; API key settings</title>
<style>body{font:16px system-ui;background:#09131f;color:#eef5ff;margin:0}main{max-width:760px;margin:auto;padding:20px}a{color:#72c8ff}h1{font-size:24px}section{padding:16px;background:#122536;border-radius:16px;margin:14px 0}label{display:block;margin:12px 0 5px;color:#abc1d2}input,button,select{font:inherit;background:#294254;color:#f5faff;border:0;border-radius:9px;padding:12px;margin:4px 0;max-width:100%;box-sizing:border-box}input{width:100%}button{cursor:pointer}button.primary{background:#53e1bb;color:#09202b}button:disabled{opacity:.5;cursor:default}.options{display:flex;gap:8px;flex-wrap:wrap}small,#status{color:#abc1d2}.result{width:100%;text-align:left}h2{font-size:18px;margin-top:0}</style>
<main><a href="/">← Dashboard</a><h1>Location &amp; API key settings</h1><p id="status" role="status">Connecting…</p>
<section><h2>API Keys</h2>
<p><small>Keys are stored on this ESP32. Values are never returned to the browser. Enter keys only on your trusted local Wi-Fi; this dashboard uses HTTP, not HTTPS. You can also enter them directly on the touchscreen.</small></p>
<label for="waqiKey">WAQI token · <a target="_blank" rel="noreferrer noopener" href="https://aqicn.org/data-platform/token/">Get a token</a></label>
<p id="waqiStatus">Not configured</p><input id="waqiKey" type="password" maxlength="160" autocomplete="new-password" spellcheck="false" placeholder="Enter or replace token"><div class="options"><button id="showWAQI" type="button" aria-controls="waqiKey" aria-pressed="false">Show token</button><button id="saveWAQI" class="primary">Save WAQI token</button><button id="removeWAQI">Remove WAQI token</button></div>
<label for="cpcbKey">Data.gov.in key · <a target="_blank" rel="noreferrer noopener" href="https://data.gov.in/">Get an API key</a></label>
<p id="cpcbStatus">Not configured</p><input id="cpcbKey" type="password" maxlength="160" autocomplete="new-password" spellcheck="false" placeholder="Enter or replace key"><div class="options"><button id="showCPCB" type="button" aria-controls="cpcbKey" aria-pressed="false">Show key</button><button id="saveCPCB" class="primary">Save CPCB key</button><button id="removeCPCB">Remove CPCB key</button></div>
<label for="modelToggle">Allow estimated outdoor AQI (Open-Meteo)</label><select id="modelToggle"><option value="0">Off · measured stations only</option><option value="1">On · allow labeled estimates</option></select><button id="saveModel">Save</button>
<p><small>Without keys or modeled AQI, the monitor displays indoor readings only.</small></p>
<label for="scale">Indoor AQI scale</label><select id="scale"><option value="US">US EPA</option><option value="India">India CPCB</option></select><button id="saveScale">Save</button><p id="scaleNote"><small></small></p>
<button id="testKeys">Test / refresh outdoor data</button><p id="apiNotice" role="status"></p></section>
<section><h2>Location</h2><p id="location">—</p><button class="primary" id="auto">Use automatic IP location</button><label for="search">City or postal code, country</label><input id="search" maxlength="95" placeholder="New Delhi, India"><button id="find">Find location</button><label for="coord">Latitude, longitude</label><input id="coord" maxlength="64" placeholder="28.61, 77.21"><button id="coords">Save coordinates</button></section>
<section><h2>Outdoor AQI station</h2><p id="source">—</p><div class="options"><button id="nearest">Nearest station</button><button id="cpcb">Find India stations</button><button id="waqi">Find US stations</button><button id="model">Model only</button></div><small>Station access depends on the configured CPCB or WAQI API key. Model data is labeled as an estimate.</small></section>
<section id="results" hidden><h2 id="resultTitle">Results</h2><div id="matches"></div></section>
<section><h2>Refresh interval</h2><select id="interval"><option value="1">1 minute</option><option value="5">5 minutes</option><option value="10">10 minutes</option><option value="15">15 minutes</option><option value="30">30 minutes</option><option value="60">60 minutes</option></select> <button id="saveInterval">Save</button> <button id="refresh">Refresh now</button><p><small>Stations may publish less frequently than the selected interval.</small></p></section>
<p><small>Settings are saved on your monitor. Changes do not modify its system clock, Wi-Fi or Matter pairing.</small></p></main>
<script>
'use strict';const $=id=>document.getElementById(id);let csrf='',busy=false,timer=0,serial=0,ready=false,state={};
async function load(){
 try{
 const r=await fetch('/api/settings',{cache:'no-store',credentials:'same-origin'});if(!r.ok)throw Error(r.status===403?'Set a web password on the touchscreen (Settings → Connectivity → Local web server) to enable browser configuration.':'Unable to read settings.');
 const d=await r.json();csrf=d.nonce;ready=true;state=d;
 $('waqiStatus').textContent=d.waqi_configured?(d.waqi_live?'Configured · station live':'Configured · no fresh station'):'Not configured';
 $('cpcbStatus').textContent=d.cpcb_configured?(d.cpcb_live?'Configured · station live':(d.cpcb_status||'Configured · no fresh station')):'Not configured';
 $('apiNotice').textContent=d.api_save_error?'API settings could not be saved. Retry.':'';
 if(document.activeElement!==$('scale'))$('scale').value=d.indoor_scale;
 if(document.activeElement!==$('modelToggle'))$('modelToggle').value=d.allow_model?'1':'0';
 $('scaleNote').textContent=d.scale_locked?'WAQI-only mode uses US EPA for indoor and outdoor.':'Indoor AQI scale is independent of the station scale.';
 $('location').textContent=d.place; $('source').textContent=d.source;
 if(document.activeElement!==$('interval'))$('interval').value=String(d.interval);
 $('status').textContent=d.save_error?'Setting could not be saved to flash.':d.busy?'Searching online…':'Connected · version '+d.version;
 $('results').hidden=!d.query_kind;
 if(d.query_kind){$('resultTitle').textContent=d.query_kind===1?'Matching locations':'Nearby stations';const list=$('matches');list.replaceChildren();
 if(d.busy){list.textContent='Searching…';}else if(!d.results.length){list.textContent=d.message||'No results';}
 else d.results.forEach((x,i)=>{const b=document.createElement('button');b.className='result';b.textContent=x.label;b.onclick=()=>action('choose',{index:i,serial:d.serial});list.append(b);});
 }
 updateControls();
 }catch(e){ready=false;$('status').textContent=e.message;document.querySelectorAll('button').forEach(b=>b.disabled=true);}
 finally{clearTimeout(timer);timer=setTimeout(load,1500);}
}
async function action(op,args={}){
 if(!ready||busy)return;busy=true;
 try{const q=new URLSearchParams({op,nonce:csrf,...args});const r=await fetch('/api/settings',{method:'POST',credentials:'same-origin',body:q});if(!r.ok)throw Error((await r.text())||'Request failed');await load();}
 catch(e){$('status').textContent=e.message;}finally{busy=false;updateControls();}
}
function updateControls(){
 document.querySelectorAll('button').forEach(b=>b.disabled=!ready||busy);
 for(const [id,allowed] of [['waqi',state.waqi_configured],['cpcb',state.cpcb_configured],['removeWAQI',state.waqi_configured],['removeCPCB',state.cpcb_configured],['model',state.allow_model],['saveScale',!state.scale_locked]])if(!allowed)$(id).disabled=true;
 $('scale').disabled=state.scale_locked;
}
function showDraft(id,visible){
 const el=$(id),waqi=id==='waqiKey',button=$(waqi?'showWAQI':'showCPCB');
 el.type=visible?'text':'password';button.textContent=(visible?'Hide ':'Show ')+(waqi?'token':'key');button.setAttribute('aria-pressed',String(visible));
}
$('showWAQI').onclick=()=>showDraft('waqiKey',$('waqiKey').type==='password');
$('showCPCB').onclick=()=>showDraft('cpcbKey',$('cpcbKey').type==='password');
addEventListener('pagehide',()=>{for(const id of ['waqiKey','cpcbKey']){$(id).value='';showDraft(id,false);}});
async function saveKey(id,op){const el=$(id);const value=el.value.trim();showDraft(id,false);if(!value||!ready||busy)return;el.value='';await action(op,{value});}
$('saveWAQI').onclick=()=>saveKey('waqiKey','waqi_key');$('saveCPCB').onclick=()=>saveKey('cpcbKey','cpcb_key');
$('removeWAQI').onclick=()=>{if(confirm('Remove WAQI token?'))action('remove_waqi')};$('removeCPCB').onclick=()=>{if(confirm('Remove CPCB key?'))action('remove_cpcb')};
$('saveModel').onclick=()=>action('allow_model',{value:$('modelToggle').value});$('saveScale').onclick=()=>action('scale',{value:$('scale').value});
$('testKeys').onclick=()=>action('refresh');
$('auto').onclick=()=>action('auto');$('find').onclick=()=>action('search',{value:$('search').value});
$('coords').onclick=()=>action('coords',{value:$('coord').value});$('nearest').onclick=()=>action('nearest');$('model').onclick=()=>action('model');
$('cpcb').onclick=()=>action('india');$('waqi').onclick=()=>action('us');$('refresh').onclick=()=>action('refresh');
$('saveInterval').onclick=()=>action('interval',{value:$('interval').value});load();
</script></html>)HTML";
}
