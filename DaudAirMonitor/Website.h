#pragma once
namespace website {
static const char page[]=R"DaudWeb(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#08131f"><link rel="icon" href="data:,">
<title>Daud Air Monitor</title>
<style>
:root{color-scheme:dark;--bg:#08131f;--panel:#122536;--ink:#f5faff;--dim:#adc2d3;--rim:#294254;--mint:#53e1bb;--blue:#71c8ff;--lilac:#b29afa;--gold:#ffc479}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 -apple-system,BlinkMacSystemFont,Inter,"Segoe UI",sans-serif;font-variant-numeric:tabular-nums}
main{max-width:1000px;margin:0 auto;padding:0 20px 36px}header,.row,summary{display:flex;align-items:center;justify-content:space-between;gap:12px}
header{padding:21px 2px}h1,h2,p{margin:0}h1{display:flex;align-items:center;gap:12px;font-size:24px;letter-spacing:-.8px}h2,summary{font-size:18px;letter-spacing:-.35px;font-weight:650}
small,.sub,footer{color:var(--dim);font-size:14px}
#status{display:flex;gap:8px;align-items:center;font-size:15px;color:var(--mint);font-weight:600}#status:before{content:'';width:9px;height:9px;background:currentColor;border-radius:10px}
.dash{display:grid;grid-template-columns:41% minmax(0,1fr);gap:14px}
section,details{background:var(--panel);border-radius:24px;padding:21px}
#maincard{display:flex;flex-direction:column;justify-content:space-between;text-align:center}
#dial{width:100%;max-height:320px;height:auto;display:block;margin:4px auto 0}
#side{display:grid;min-width:0;grid-template-columns:minmax(0,1fr);grid-template-rows:1fr auto;gap:14px}
#pm,#indoor{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));text-align:center;align-items:center;padding:20px 8px}
#pm button{min-width:0;display:block;font:inherit;font-weight:650;width:100%;background:none;color:var(--ink);padding:0 8px;border-radius:0}
#pm button+button,#indoor>div+div{border-left:1px solid var(--rim)}
#pm svg{max-width:225px;width:100%;display:block;margin:0 auto}
#indoor{grid-template-columns:repeat(3,minmax(0,1fr));padding:25px 0}
#indoor span{font-weight:650;color:var(--lilac)}#indoor div+div span{color:var(--gold)}#indoor div:last-child span{color:var(--blue)}
#indoor b{display:block;font-size:32px;letter-spacing:-1px;margin:6px 0 0}
#category{font-size:26px;font-weight:700;letter-spacing:-.65px}
#trend,details,.note{margin-top:14px}button,summary{cursor:pointer}
button{font:inherit;font-size:14px;font-weight:600;color:var(--dim);border:0;background:transparent;padding:10px 15px;border-radius:10px}
button:focus-visible,summary:focus-visible{outline:2px solid var(--mint);outline-offset:3px}
button[aria-pressed=true]{background:#1c4649;color:var(--mint)}
#trend svg{display:block;width:100%;margin:16px 0 0;overflow:visible}
#axis,#hint{font-size:13px;color:var(--dim)}
#hint{display:none}#hint.show{display:block;padding-top:10px}
details{padding:18px 22px}summary:after{content:'+';font-weight:500;color:var(--mint);font-size:24px}details[open] summary:after{content:'−'}summary::-webkit-details-marker{display:none}
#raw{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:16px 24px;margin:12px 0 4px}
#raw>div{padding-top:11px;border-top:1px solid var(--rim)}#raw b{display:block;margin-top:3px;font-size:21px}#raw small{font-weight:400;white-space:nowrap}
.note{padding:4px 3px;color:var(--dim);font-size:14px}.note p{max-width:800px}
footer{border-top:1px solid var(--rim);margin-top:17px;padding-top:15px}
#demo{padding:13px 18px;margin-bottom:14px;background:#15333c;border-radius:16px}
#demo label{display:block;font-weight:600;margin-bottom:5px}
#demo input{width:100%;accent-color:var(--mint);display:block}
@media(max-width:750px){
 main{max-width:565px;padding:0 12px 26px}header{padding:16px 5px}h1{font-size:22px}h2,summary{font-size:17px}
 section,details{border-radius:19px;padding:16px}.dash{display:flex;flex-direction:column;gap:10px}
 #side{gap:10px}#dial{height:255px;margin:3px auto 0}#category{font-size:24px}
 #pm{padding:15px 5px 7px}#pm svg{max-width:205px}
 #indoor{padding:15px 0}#indoor span,small,.sub{font-size:13px}#indoor b{font-size:26px;margin-top:4px}
 #trend,details,.note{margin-top:10px}#trend .row{align-items:flex-start;flex-direction:column;gap:9px}
 #buttons{display:flex;width:100%;gap:5px}#buttons button{flex:1;padding:10px 0}
 #raw{grid-template-columns:repeat(2,minmax(0,1fr));gap:13px}
 #status{font-size:14px}footer{font-size:13px}
}
@media(max-width:360px){#indoor span{font-size:11px}#indoor b{font-size:24px}#raw b{font-size:18px}#raw small{font-size:12px}}
a{color:var(--blue);text-underline-offset:3px}
#indoor div span,#indoor div+div span,#indoor div:last-child span{color:var(--dim)}
#indoor small{display:block}
#outside{margin-top:14px}#outside[hidden]{display:none!important}
#outside h2{display:flex;gap:10px;align-items:center}
#outside .row{flex-wrap:wrap;gap:5px}
#place{font-size:15px;overflow-wrap:anywhere}
.pair{display:grid;grid-template-columns:1fr 1fr;margin:16px 0}
.pair>div+div{border-left:1px solid var(--rim);padding-left:25px}
.pair b{font-size:34px;line-height:1.25;letter-spacing:-1px}
.pair strong{font-size:16px}
.pair .numbers{display:flex;align-items:baseline;gap:10px;flex-wrap:wrap}
.pair .sub{color:var(--ink);font-weight:600}
#credit{border-top:1px solid var(--rim);padding-top:12px;font-size:13px;color:var(--dim);overflow-wrap:anywhere}
#description,#reporter{display:block}
#raw em{display:block;font-size:14px;font-style:normal;font-weight:600}
#guide{background:transparent;border:1px solid var(--rim)}
#guide p{color:var(--dim);margin:12px 0;font-size:14px}
#guide h3{font-size:16px;margin:0}
.rule{display:grid;grid-template-columns:minmax(112px,1fr) 3fr;gap:12px;padding-top:14px;margin-top:14px;border-top:1px solid var(--rim)}
.rule div span{white-space:nowrap;display:inline-block;padding-right:14px;font-size:14px}
.rule b{font-weight:550}
.rule p{grid-column:1/-1;margin:0!important}
.saved{display:flex;align-items:center;gap:5px}
.saved i{width:9px;height:9px;background:currentColor;border-radius:50%;display:inline-block;margin-right:5px}
#demo{display:flex;align-items:center;justify-content:space-between;flex-wrap:wrap;gap:10px}
#demo label{margin:0;font-size:15px}#sample{max-width:100%;background:var(--bg);color:var(--ink);border:1px solid var(--rim);border-radius:9px;font:inherit;padding:9px;min-height:42px}
@media(max-width:750px){
 #outside{margin-top:10px}.pair{margin:12px 0}.pair>div+div{padding-left:14px}.pair b{font-size:29px}
 .pair .numbers{display:block}.pair strong{font-size:14px;display:block}
 .pair small{font-size:12px}.rule{display:block}.rule h3{margin-bottom:7px}.rule p{padding-top:6px}
 #indoor small{font-size:12px}h1{font-size:20px;gap:8px}#status{font-size:13px}
 #raw b{font-size:20px}#raw em{font-size:13px;margin-top:2px}
}
@media(max-width:410px){header{gap:5px}#status{max-width:92px}h1 svg{width:27px}#indoor small{font-size:11px}}
@media(max-width:360px){h1{font-size:17px}#status{font-size:12px}#indoor b{font-size:22px}#indoor small{font-size:10.5px}#raw b{font-size:17px}h1 svg{width:22px}}
</style></head>
<body><main>
<header><h1><svg width="35" height="32" viewBox="-1 0 37 34" fill="none" stroke="#53e1bb" stroke-width="3.3" stroke-linecap="round" aria-hidden="true"><path d="M2 10H13a4.2 4.2 0 1 0 -4-5M1 17H28a5 5 0 1 0 -5-7M6 24H20a4.2 4.2 0 1 1 -4 5"/></svg><span id="deviceName">Daud Air Monitor</span></h1>
<span role="status" id="status">Connecting</span></header>
<p><a href="/settings">Location &amp; API key settings</a></p>

<div class="dash">
<section id="maincard"><div class="row"><h2>Particle AQI</h2><span id="period" class="sub">India · Estimate</span></div>
<svg id="dial" viewBox="0 0 338 300" role="img" aria-label="Particle estimate"></svg>
<div id="category">Waiting for data</div></section>
<div id="side">
<section id="pm" aria-label="Particle measurements">
<button data-trend="0" title="Show PM2.5 trend">PM2.5<svg id="fine" viewBox="0 0 200 166" role="img"></svg></button>
<button data-trend="1" title="Show PM10 trend">PM10<svg id="coarse" viewBox="0 0 200 166" role="img"></svg></button>
</section>
<section id="indoor" aria-label="Indoor measurements">
<div><span>CO₂</span><b id="co2">—</b><small>ppm</small></div>
<div><span>Temperature</span><b id="temp">—</b><small>°C</small></div>
<div><span>Humidity</span><b id="rh">—</b><small>% RH</small></div></section>
</div></div>
<section id="outside" hidden aria-label="Outdoor air quality">
<div class="row"><h2>Outside</h2><span id="place" class="sub"></span></div>
<div class="pair">
<div><div class="sub">Temperature</div><div class="numbers"><b id="outTemp">—</b><strong id="tempGrade"></strong></div><small id="weatherAge"></small></div>
<div><div class="sub" id="outScale">India AQI</div><div class="numbers"><b id="outAQI">—</b><strong id="airGrade"></strong></div><small id="aqiAge"></small></div>
</div>
<div id="credit"><span id="description"></span><span id="reporter"></span>
<span id="provider">Weather by <a rel="noreferrer noopener" target="_blank" href="https://open-meteo.com/">Open-Meteo</a>. <span id="model">Air model by <a rel="noreferrer noopener" target="_blank" href="https://open-meteo.com/en/docs/air-quality-api">Open-Meteo</a> and <a rel="noreferrer noopener" target="_blank" href="https://confluence.ecmwf.int/display/CKB/CAMS%2BRegional%3A%2BEuropean%2Bair%2Bquality%2Banalysis%2Band%2Bforecast%2Bdata%2Bdocumentation">CAMS</a>.</span><span id="station">Station feed via the <a rel="noreferrer noopener" target="_blank" href="https://aqicn.org/">World Air Quality Index project</a>.</span></span>
</div></section>
<section id="trend"><div class="row"><div><h2>Last 24 hours</h2><div class="sub" id="unit"></div></div>
<div id="buttons" role="group" aria-label="Select trend"><button data-trend="0" aria-pressed="true">PM2.5</button><button data-trend="1">PM10</button><button data-trend="2">CO₂</button></div></div>
<svg id="plot" height="174" role="img" aria-label="Hourly trend"></svg>
<div id="hint"></div></section>
<details open><summary>Latest sensor readings</summary><div id="raw"></div></details>
<details id="guide"><summary>What the colors mean</summary><p>Tap any card on the touchscreen’s Readings page to see its scale. On this dashboard, the color and word beside each number describe that reading alone.</p><div class="rule"><h3>PM2.5 <small>µg/m³</small></h3><div id="pm25Guide"><span class="saved" style="color:#53e1a3"><i></i><b>0–30</b> Good</span><span class="saved" style="color:#ffdb62"><i></i><b>31–60</b> Satisfactory</span><span class="saved" style="color:#ffa45b"><i></i><b>61–90</b> Moderate</span><span class="saved" style="color:#ff7774"><i></i><b>91–120</b> Poor</span><span class="saved" style="color:#cf9aff"><i></i><b>121–250</b> Very poor</span><span class="saved" style="color:#ff68ad"><i></i><b>251+</b> Severe</span></div><p>Official AQI uses longer averaging periods. This monitor estimates short-term levels. The dial uses up to one minute of data. Readings shows the latest sample.</p></div><div class="rule"><h3>PM10 <small>µg/m³</small></h3><div id="pm10Guide"><span class="saved" style="color:#53e1a3"><i></i><b>0–50</b> Good</span><span class="saved" style="color:#ffdb62"><i></i><b>51–100</b> Satisfactory</span><span class="saved" style="color:#ffa45b"><i></i><b>101–250</b> Moderate</span><span class="saved" style="color:#ff7774"><i></i><b>251–350</b> Poor</span><span class="saved" style="color:#cf9aff"><i></i><b>351–430</b> Very poor</span><span class="saved" style="color:#ff68ad"><i></i><b>431+</b> Severe</span></div><p>Official AQI uses longer averaging periods. This monitor estimates short-term levels. The dial uses up to one minute of data. Readings shows the latest sample.</p></div><div class="rule"><h3>PM1 <small>µg/m³</small></h3><div></div><p>PM1 has no separate AQI band. The colors below refer to PM2.5. The PM1 number is measured. Its color follows the PM2.5 sample.</p></div><div class="rule"><h3>PM4 <small>µg/m³</small></h3><div></div><p>PM4 has no separate AQI band. The colors below refer to PM10. The PM4 number is measured. Its color follows the PM10 sample.</p></div><div class="rule"><h3>CO₂ <small>ppm</small></h3><div><span class="saved" style="color:#53e1a3"><i></i><b>Below 800</b> Good</span><span class="saved" style="color:#ffdb62"><i></i><b>800–1500</b> Fair</span><span class="saved" style="color:#ff7774"><i></i><b>Over 1500</b> High</span></div><p>CO₂ indicates ventilation in occupied rooms. Look for sustained changes. Persistent levels above 1500 ppm suggest poor ventilation.</p></div><div class="rule"><h3>Temperature <small>°C</small></h3><div><span class="saved" style="color:#71c8ff"><i></i><b>Below 10</b> Cold</span><span class="saved" style="color:#71c8ff"><i></i><b>10 to &lt;18</b> Cool</span><span class="saved" style="color:#53e1a3"><i></i><b>18–24</b> In range</span><span class="saved" style="color:#ffdb62"><i></i><b>Over 24 to &lt;30</b> Warm</span><span class="saved" style="color:#ffa45b"><i></i><b>30 to &lt;35</b> Hot</span><span class="saved" style="color:#ff7774"><i></i><b>35+</b> Very hot</span></div><p>18–24 °C is a comfort reference. Personal preferences and climate vary. Colors are display cues. They do not indicate a heat or cold emergency.</p></div><div class="rule"><h3>Humidity <small>% RH</small></h3><div><span class="saved" style="color:#ffdb62"><i></i><b>Below 30</b> Dry</span><span class="saved" style="color:#53e1a3"><i></i><b>30–50</b> Ideal</span><span class="saved" style="color:#ffdb62"><i></i><b>Over 50 to &lt;60</b> Humid</span><span class="saved" style="color:#ffa45b"><i></i><b>60–80</b> High</span><span class="saved" style="color:#ff7774"><i></i><b>Above 80</b> Very high</span></div><p>The US EPA recommends 30–50% indoor humidity where practical. 60–80% is high. Above 80% is very high and can encourage mold growth.</p></div><div class="rule"><h3>VOC <small>index</small></h3><div><span class="saved" style="color:#53e1a3"><i></i><b>1 to &lt;150</b> Low</span><span class="saved" style="color:#ffdb62"><i></i><b>150 to &lt;250</b> Raised</span><span class="saved" style="color:#ffa45b"><i></i><b>250 to &lt;400</b> High</span><span class="saved" style="color:#ff7774"><i></i><b>400–500</b> Very high</span></div><p>The VOC index compares recent conditions with a baseline near 100. Colors follow Sensirion fan examples. They do not measure toxicity.</p></div><div class="rule"><h3>NOₓ <small>index</small></h3><div><span class="saved" style="color:#53e1a3"><i></i><b>1 to &lt;20</b> Low</span><span class="saved" style="color:#ffdb62"><i></i><b>20 to &lt;150</b> Raised</span><span class="saved" style="color:#ffa45b"><i></i><b>150 to &lt;300</b> High</span><span class="saved" style="color:#ff7774"><i></i><b>300–500</b> Very high</span></div><p>The NOₓ index compares recent conditions with a baseline near 1. Colors follow Sensirion fan examples. They do not measure toxicity.</p></div><div class="rule" id="outGuide"><h3 id="outGuideTitle">Outdoor US AQI</h3><div id="outGuideBands"><span style="color:#53e1a3">0–50 Good</span><span style="color:#ffdb62">51–100 Moderate</span><span style="color:#ffa45b">101–150 Unhealthy for sensitive groups</span><span style="color:#ff7774">151–200 Unhealthy</span><span style="color:#cf9aff">201–300 Very unhealthy</span><span style="color:#ff68ad">301+ Hazardous</span></div><p>Outdoor temperature uses the same visual bands as room temperature. Its green band is labeled mild. AQI and temperature may have different observation times.</p></div>
<p>Sources include <a rel="noreferrer noopener" target="_blank" href="https://airquality.cpcb.gov.in/ccr_docs/About_AQI.pdf">India’s CPCB</a>, <a rel="noreferrer noopener" target="_blank" href="https://www.airnow.gov/aqi/aqi-basics/">AirNow</a>, <a rel="noreferrer noopener" target="_blank" href="https://www.hse.gov.uk/ventilation/using-co2-monitors.htm">HSE</a>, <a rel="noreferrer noopener" target="_blank" href="https://www.epa.gov/mold/brief-guide-mold-moisture-and-your-home">US EPA</a>, <a rel="noreferrer noopener" target="_blank" href="https://iris.who.int/bitstream/handle/10665/276001/9789241550376-eng.pdf?sequence=1">WHO</a> and <a rel="noreferrer noopener" target="_blank" href="https://sensirion.com/en/media/documents/ACD82D45/6294DFC0/Info_Note_Integration_VOC_NOx_Sensor.pdf">Sensirion</a>.</p>
<p>In automatic mode, <a rel="noreferrer noopener" target="_blank" href="https://ipwho.is/">ipwho.is</a> estimates the city from the device’s public IP. An ISP or VPN can place you in another city. Select a location in the Location settings page. Station API credentials are managed in Settings &gt; API Keys and are never returned to the browser.</p></details>
<div class="note"><p id="context">The face tracks the higher of the PM2.5 and PM10 estimates. The display uses up to 60 seconds of readings and India's particle breakpoints. Official Indian AQI requires more pollutants and longer averages. Outdoor US AQI uses a different scale. Avoid comparing the two numbers directly.</p></div>
<footer class="row"><span>SEN66 · Local dashboard</span><span id="age"></span></footer>
<noscript>This dashboard needs JavaScript enabled.</noscript>
</main>
<script>
'use strict';
const $=id=>document.getElementById(id);
const light='#f5faff',muted='#abc1d2',track='#294254',ink='#09202b',mint='#53e1bb',blue='#71c8ff';
const levels=['#53e1a3', '#ffdb62', '#ffa45b', '#ff7774', '#cf9aff', '#ff68ad', '#71c8ff'];
const series=['PM2.5','PM10','CO₂'],seriesInk=[mint,blue,'#b29afa'];
const finite=Number.isFinite;
let active=0,last={},stamp=0;
function num(v,precision=0){return finite(v)?v.toFixed(precision):'—'}
function dot(x,y,r,c){return '<circle cx="'+x+'" cy="'+y+'" r="'+r+'" fill="'+c+'"/>'}
function point(x,y,r,a){return [x+r*Math.cos(a*Math.PI/180),y+r*Math.sin(a*Math.PI/180)]}
function line(d,c,w){return '<path d="'+d+'" fill="none" stroke="'+c+'" stroke-width="'+w+'" stroke-linecap="round"/>'}
function arc(x,y,r,a,b,c,w){return b<=a?'':line('M'+point(x,y,r,a)+' A'+r+' '+r+' 0 '+(b-a>180?1:0)+' 1 '+point(x,y,r,b),c,w)}
function txt(x,y,s,n,c,weight=600,align='middle'){
 return '<text text-anchor="'+align+'" x="'+x+'" y="'+y+'" fill="'+c+'" font-size="'+n+'" font-weight="'+weight+'">'+s+'</text>'}
function face(m,c){
 let s=dot(169,109,46,c);
 if(m==='wait')return s+[-17,0,17].map(i=>dot(169+i,109,4,muted)).join('');
 s+=line('M153 96v7 M185 96v7',ink,7);
 if(m==='sad')s+=line('M148 92l10 -5 M180 87l10 5',ink,3.5)+line('M153 130 Q169 111 185 130',ink,5);
 else if(m==='neutral')s+=line('M155 123h28',ink,5);
 else s+=line('M152 119 Q169 141 186 119',ink,5)+line('M141 113h5 M192 113h5','#3ab68b',5);
 return s
}
function gauge(d) {
 const ok=finite(d.aqi),c=ok?levels[d.band]:track,ends=d.display_scale==="US"?[0,50,100,150,200,300,500]:[0,50,100,200,300,400,500];
 let s='',n=ok?(d.display_scale!=='US'&&d.aqi===401?'401+':d.aqi):'—';
 for(let j=0;j<6;j++)s+=arc(169,160,142,140+.52*ends[j]+(j?3.4:0),140+.52*ends[j+1]-(j<5?3.4:0),ok?levels[j]:track,12);
 for(let i=0;i<=50;i++){
  const a=140+i*5.2;
  s+=line('M'+point(169,160,129,a)+'L'+point(169,160,i%5===0?121:125,a),i%5===0?muted:track,i%5===0?2:1.5)
 }
 if(ok){
  const [x,y]=point(169,160,142,140+(d.display_scale!=="US"&&d.aqi===401?450:d.aqi)*.52);
  s+=dot(x,y,13,ink)+dot(x,y,10.5,light)+dot(x,y,6,c)
 }
 s+=face(ok?d.mood:'wait',c)+txt(169,228,n,76,ok?c:muted,700);
 const driver=d.leads==='PM2.5'?'PM2.5 leads':d.leads==='PM10'?'PM10 leads':'Both contribute';
 s+=txt(169,276,ok?driver:'Awaiting particles',17,muted);
 $('dial').innerHTML=s;
 $('dial').setAttribute('aria-label','Particle estimate '+n+', '+(ok?d.category:d.state));
 $('category').textContent=ok?d.category:d.state;
 $('category').style.color=ok?c:muted;
 $('period').textContent=(d.display_scale||'India')+' · '+(d.samples>=55?'1 min est.':'Estimate');
}
function tone(pair){return levels[(pair||[])[0]]||muted}
function label(pair){return (pair||[])[1]||'No data'}
function mini(id,v,max,pair) {
 const c=tone(pair);
 const n=num(v,v<100?1:0);let s=arc(100,94,79,145,395,track,10);
 if(finite(v)){
  const a=145+250*Math.min(1,Math.max(0,v/max)),[x,y]=point(100,94,79,a);
  s+=arc(100,94,79,145,a,c,10)+dot(x,y,7,c)+dot(x,y,3.5,ink)
 }
 $(id).innerHTML=s+txt(100,99,n,n.length>4?37:43,c,700)+txt(100,128,'µg/m³',17,muted,500)+txt(100,157,label(pair),16,c);
 $(id).setAttribute('aria-label',n+' micrograms per cubic metre, '+label(pair))
}
function plot(){
 const obj=$('plot'),w=Math.max(obj.clientWidth,228),l=46,r=w-9,b=143,h=127;
 const values=(last.history||[])[active]||[],present=values.filter(finite),color=seriesInk[active];
 const max=Math.max(active===2?500:10,...present),step=active===2?200:max<50?10:max<200?20:100,top=Math.ceil(max/step)*step;
 $('unit').textContent=series[active]+' · 5 min bins · '+(active===2?'ppm':'µg/m³');
 let s='',p='',u,v,link=false;
 for(let j=0;j<=2;j++){
   let y=b-j*h/2;
   s+=line('M'+l+' '+y+'H'+r,track,1)+txt(l-10,y+4,top*j/2,12,muted,500,'end')
 }
 s+=txt(l,169,'24 h ago',12,muted,500,'start')+txt((l+r)/2,169,'12 h ago',12,muted,500)+txt(r,169,'Now',12,muted,500,'end');
 values.forEach((value,j)=>{
   if(!finite(value)){link=false;return}
   u=l+j*(r-l)/Math.max(1,values.length-1);v=b-value/top*h;p+=(link?'L':'M')+u+','+v;
   if(!link)s+=dot(u,v,2.2,color);link=true
 });
 if(p)s+=line(p,color,2.7)+dot(u,v,5,color)+dot(u,v,2,ink);
 else s+=txt((l+r)/2,82,last.state==='Offline'?'Offline':'Waiting for a full minute',13,muted,500);
 obj.setAttribute('viewBox','0 0 '+w+' 174');obj.innerHTML=s;
 obj.setAttribute('aria-label',series[active]+', '+present.length+' five-minute bins'+(present.length?', range '+num(Math.min(...present),1)+' to '+num(Math.max(...present),1):''));
 $('hint').classList.toggle('show',!!last.flags);
 $('hint').textContent=last.flags?'Check sensor. Device status 0x'+last.flags.toString(16).toUpperCase():'';
 document.querySelectorAll('#buttons button').forEach((e,i)=>e.setAttribute('aria-pressed',String(i===active)))
}
document.querySelectorAll('button[data-trend]').forEach(el=>el.addEventListener('click',()=>{
 active=Number(el.dataset.trend);plot();
 if(el.closest('#pm'))$('trend').scrollIntoView({block:'nearest'})
}));
addEventListener('resize',plot);
function put(id,value,c=muted){const el=$(id);el.textContent=value;el.style.color=c}
function tempValue(v,d){return finite(v)&&d.temperature_unit==='F'?v*1.8+32:v}
function outside(o={},d={}){
 $('outside').hidden=!d.outdoor_configured;
 if(!d.outdoor_configured)return;
 const us=(d.outdoor_scale||d.display_scale)==='US',source=us?o.source:o.india_source,aq=us?o.us_aqi:o.india_aqi,
 grade=us?o.airGrade:o.indiaGrade,old=us?o.aqi_age_min:o.india_age_min,
 name=us?o.station:o.india_station,agency=us?o.agency:o.india_agency,km=us?o.km:o.india_km,
 station=source==='WAQI station'||source==='CPCB station'||source==='CPCB PM',
 a=finite(aq),t=finite(o.temperature),unit=d.temperature_unit==='F'?'°F':'°C';
 const location=o.place?o.place+' · '+(o.mode==='IP'?'approximate by IP':'manual location'):o.enabled===false?'Lookup off':!o.enabled?'—':o.note||(!o.clock?'Waiting for internet time':'Finding location…');
 put('place',location);put('outScale',(us?'US':'India')+' AQI');
 put('outTemp',t?num(tempValue(o.temperature,d),1)+' '+unit:'—',tone(o.tempGrade));
 put('outAQI',num(aq),tone(grade));put('tempGrade',label(o.tempGrade),tone(o.tempGrade));put('airGrade',label(grade),tone(grade));
 const age=(v,n)=>v?n+' min ago':n>=0?'Expired':'';
 put('weatherAge',[t?'Open-Meteo':'',age(t,o.temperature_age_min),o.weather_note].filter(Boolean).join(' · '));
 put('aqiAge',[a?(station?source:'Open-Meteo · modeled estimate'):'',age(a,old),!us&&a&&o.india_partial?'Partial estimate':''].filter(Boolean).join(' · '));
 $('station').hidden=!a||!station||!us;$('model').hidden=!a||station;$('provider').hidden=!o.enabled;
 put('description',o.enabled===false?'Connect to home Wi-Fi for outdoor data.':a&&station?name+(finite(km)?' · about '+num(km,1)+' km':''):o.place?((us?o.note:o.india_note)||'Requesting outdoor air data…'):'');
 put('reporter',station&&a?'Reporting agency · '+agency:'');
}
function legendBands(id,values,words){
 const el=$(id);el.replaceChildren();
 values.forEach((value,i)=>{const sp=document.createElement('span'),b=document.createElement('b');sp.className='saved';sp.style.color=levels[i];b.textContent=value;sp.append(b,' '+words[i]);el.append(sp);});
}
function selectedGuide(d){
 const us=d.display_scale==='US',labels=us?['Good','Moderate','Sensitive groups','Unhealthy','Very unhealthy','Hazardous']:['Good','Satisfactory','Moderate','Poor','Very poor','Severe'];
 legendBands('pm25Guide',us?['0–9','9.1–35.4','35.5–55.4','55.5–125.4','125.5–225.4','225.5+']:['0–30','31–60','61–90','91–120','121–250','251+'],labels);
 legendBands('pm10Guide',us?['0–54','55–154','155–254','255–354','355–424','425+']:['0–50','51–100','101–250','251–350','351–430','431+'],labels);
 const ous=d.outdoor_scale==='US';
 $('outGuide').hidden=!d.outdoor_configured;
 $('outGuideTitle').textContent='Outdoor '+(ous?'US':'India')+' AQI';
 legendBands('outGuideBands',ous?['0–50','51–100','101–150','151–200','201–300','301+']:['0–50','51–100','101–200','201–300','301–400','401+'],ous?['Good','Moderate','Sensitive groups','Unhealthy','Very unhealthy','Hazardous']:['Good','Satisfactory','Moderate','Poor','Very poor','Severe']);
}
function render(d){
 last=d;
 put('status',d.state,d.current&&!d.flags?mint:'#ffc479');
 const g=d.ratings||{},tempUnit=d.temperature_unit==='F'?'°F':'°C';
 if(d.device_name){$('deviceName').textContent=d.device_name;document.title=d.device_name;}
 const selected=Object.prototype.hasOwnProperty.call(d,'display_aqi')?{...d,aqi:d.display_aqi,category:d.display_category,band:d.display_band,mood:!finite(d.display_aqi)?'wait':d.display_aqi<=50?'happy':d.display_aqi<=100?'neutral':'sad'}:d;
 gauge(selected);mini('fine',d.pm25_avg,250,g.pm25_avg);mini('coarse',d.pm10_avg,430,g.pm10_avg);
 for(const [id,key,unit,p] of [['co2','co2','ppm',0],['temp','temperature',tempUnit,1],['rh','humidity','% RH',1]]){
   put(id,num(key==='temperature'?tempValue(d[key],d):d[key],p),tone(g[key]));$(id).nextElementSibling.textContent=unit+' · '+label(g[key])
 }
 const fields=[['PM1','pm1','µg/m³',1],['PM2.5','pm25','µg/m³',1],['PM4','pm4','µg/m³',1],['PM10','pm10','µg/m³',1],['CO₂','co2','ppm',0],['Temperature','temperature',tempUnit,1],['Humidity','humidity','% RH',1],['VOC','voc','index',1],['NOₓ','nox','index',1]];
 const raw=$('raw');raw.replaceChildren();
 for(const [name,key,u,p] of fields){
  const row=document.createElement('div'),pair=g[key],c=tone(pair);
  const title=document.createElement('span');title.className='sub';title.textContent=name;
  const val=document.createElement('b');val.style.color=c;val.textContent=num(key==='temperature'?tempValue(d[key],d):d[key],p)+' ';
  const unit=document.createElement('small');unit.textContent=u;val.append(unit);
  const tag=document.createElement('em');tag.style.color=c;tag.textContent=label(pair);
  row.append(title,val,tag);raw.append(row)
 }
 outside(d.outdoor,d);selectedGuide(d);plot();
 $('context').textContent='Indoor AQI is a short-term particle estimate on the '+(d.display_scale||'India')+' scale. Outdoor station and model figures may use different averaging periods. The reference guide uses the selected particle thresholds and Celsius temperature bands.';
}
const REFRESH_MS=5000, REQUEST_TIMEOUT_MS=4000;
let validUntil=0;
function offline(){validUntil=0;render({state:'Offline'});$('age').textContent='Reconnecting…'}
async function refresh(){
 const ctl=new AbortController(),timer=setTimeout(()=>ctl.abort(),REQUEST_TIMEOUT_MS);
 try{
  const response=await fetch('/api/air',{cache:'no-store',credentials:'same-origin',signal:ctl.signal});
  if(!response.ok)throw new Error();
  const data=await response.json();
  if(!data.state || !Array.isArray(data.history))throw new Error();
  render(data);stamp=Date.now();validUntil=stamp+REFRESH_MS+REQUEST_TIMEOUT_MS+1000;
  $('age').textContent='Updated '+new Date(stamp).toLocaleTimeString([], {hour:'2-digit',minute:'2-digit',second:'2-digit'});
 }catch(e){offline()}
 finally{clearTimeout(timer);setTimeout(refresh,REFRESH_MS)}
}
function checkAge(){if(validUntil&&Date.now()>validUntil)offline()}
setInterval(checkAge,1000);document.addEventListener('visibilitychange',checkAge);
render({state:'Connecting'});refresh();

</script></body></html>)DaudWeb";
}
