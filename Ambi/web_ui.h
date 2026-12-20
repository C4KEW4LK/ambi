// web_ui.h - single-page control UI served from flash
#pragma once
#include <pgmspace.h>

static const char INDEX_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<title>Ambi</title>
<style>
:root{--bg:#09090b;--text:#f4f4f5;--dim:#a1a1aa;--faint:#71717a;--surf:rgba(255,255,255,.035);--surf2:rgba(255,255,255,.06);--line:rgba(255,255,255,.08);--line2:rgba(255,255,255,.14);
--lava:#ff5a1f;--lava2:#ff9a1f;--acc:#ff6a1f;--ok:#86efac;--warn:#fbbf24;
--font:Inter,"Segoe UI Variable Text","SF Pro Text",system-ui,-apple-system,Roboto,"Helvetica Neue",sans-serif}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0;color:var(--text);font:15px/1.5 var(--font);-webkit-font-smoothing:antialiased;min-height:100vh;background:var(--bg)}
main{max-width:480px;margin:0 auto;padding:16px 14px 56px}
::selection{background:var(--lava);color:#fff}
/* header */
header{display:flex;align-items:center;justify-content:space-between;margin:6px 4px 20px;gap:12px}
h1{margin:0;display:flex;align-items:center;gap:10px;font:700 21px/1 var(--font);letter-spacing:-.02em}
.mark{width:14px;height:14px;background:var(--acc);flex:none}
.word{color:var(--text)}
#fwTop{font:500 11.5px var(--font);color:var(--dim);background:var(--surf2);padding:3px 9px;letter-spacing:0}
.sub{color:var(--faint);font-size:12.5px}
header .sub{margin:6px 0 0 24px}
/* cards */
.card{background:var(--surf);border:1px solid var(--line);padding:18px;margin-bottom:14px;
 box-shadow:none}
h1[style]{font:600 15px/1.2 var(--font)!important;letter-spacing:-.01em}
#curName{font:650 19px/1.2 var(--font)!important;letter-spacing:-.02em}
label{display:flex;justify-content:space-between;align-items:baseline;gap:10px;color:var(--dim);font:500 13.5px/1.35 var(--font);margin:18px 0 8px}
label:first-child{margin-top:0}
label b{color:var(--text);font-weight:600;font-variant-numeric:tabular-nums}
.note{color:var(--faint);font-size:13px;margin-top:8px;line-height:1.55}
.note b{color:var(--text);font-weight:600}
#groups .note{color:var(--dim);font:600 12px/1.3 var(--font);letter-spacing:.06em;text-transform:uppercase;display:flex;flex-wrap:wrap;gap:2px 8px}
#groups .note span{order:3;flex-basis:100%;text-transform:none;letter-spacing:0;color:var(--warn);font-weight:500}
#groups .note span:empty{display:none}
/* effect chips */
.tabs{display:flex;flex-wrap:wrap;gap:6px}
.tab{border:1px solid transparent;background:var(--surf2);color:#d4d4d8;padding:7px 13px;font-family:inherit;font-size:13.5px;font-weight:500;line-height:1.2;cursor:pointer;transition:background .15s,color .15s,box-shadow .15s}
.tab:hover{background:rgba(255,255,255,.1);color:#fff}
.tab.on{background:var(--acc);color:#fff}
.tab.fav::after{content:" \2605";font-size:11px;color:var(--lava2)}
.tab.on.fav::after{color:#fff}
.favrow{display:grid;grid-template-columns:1fr auto auto;gap:8px;align-items:center;margin-top:8px;font-size:14px}
.favrow select{width:auto;padding:7px 30px 7px 10px;font-size:13.5px}
.favrow .btn{margin:0;padding:7px 11px}
#favBtn{white-space:nowrap}
#favBtn.on{color:#fff;background:rgba(255,90,31,.16);border-color:rgba(255,90,31,.45)}
/* sliders: rounded track filled with the gradient up to the value (--p set by the script) */
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:28px;background:transparent;margin:0;cursor:pointer;--p:50%}
input[type=range]:focus{outline:none}
input[type=range]::-webkit-slider-runnable-track{height:4px;background:linear-gradient(90deg,var(--acc) var(--p),rgba(255,255,255,.12) var(--p))}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:20px;height:20px;margin-top:-7px;background:#fff;border:none;box-shadow:0 2px 8px rgba(0,0,0,.5),0 0 0 1px rgba(0,0,0,.08);transition:transform .12s}
input[type=range]:active::-webkit-slider-thumb{transform:scale(1.12);box-shadow:0 2px 8px rgba(0,0,0,.5),0 0 0 6px rgba(255,90,31,.22)}
input[type=range]:focus-visible::-webkit-slider-thumb{box-shadow:0 0 0 4px rgba(255,90,31,.35)}
input[type=range]::-moz-range-track{height:6px;background:rgba(255,255,255,.1)}
input[type=range]::-moz-range-progress{height:6px;background:var(--acc)}
input[type=range]::-moz-range-thumb{width:20px;height:20px;background:#fff;border:none;box-shadow:0 2px 8px rgba(0,0,0,.5)}
input[type=range]:disabled{opacity:.35;cursor:default}
.hsv input[type=range]{height:24px;margin:2px 0 6px;border:1px solid var(--line)}
.hsv input[type=range]::-webkit-slider-runnable-track{background:transparent;height:22px}
.hsv input[type=range]::-webkit-slider-thumb{margin-top:1px;box-shadow:0 0 0 3px rgba(255,255,255,.9),0 2px 8px rgba(0,0,0,.6);background:transparent}
.hsv input[type=range]::-moz-range-track,.hsv input[type=range]::-moz-range-progress{background:transparent}
.hsv input[type=range]::-moz-range-thumb{background:transparent;box-shadow:0 0 0 3px #fff,0 2px 8px #000}
/* switches */
.row{display:flex;align-items:center;justify-content:space-between;gap:12px}
.row>label{margin:0}
.sw{width:46px;height:28px;background:rgba(255,255,255,.14);position:relative;cursor:pointer;border:none;flex:none;transition:background .2s}
.sw::after{content:"";position:absolute;top:3px;left:3px;width:22px;height:22px;background:#fff;transition:transform .2s cubic-bezier(.3,.7,.4,1)}
.sw.on{background:var(--acc);box-shadow:none}
.sw.on::after{transform:translateX(18px)}
/* power */
#power{width:42px;height:42px;background:var(--surf2);box-shadow:inset 0 0 0 1px var(--line2);display:flex;align-items:center;justify-content:center;color:var(--faint);padding:0}
#power::after{display:none}
#power svg{display:block}
#power.on{background:var(--acc);box-shadow:none;color:#fff}
/* palettes and colour swatches */
.pals{display:grid;grid-template-columns:repeat(4,1fr);gap:10px;row-gap:28px}
.palwrap{padding-bottom:30px}
.pals2{margin-top:38px;padding-top:20px;border-top:1px solid var(--line2)}
.pal{height:40px;cursor:pointer;position:relative;box-shadow:inset 0 0 0 1px rgba(255,255,255,.1);transition:transform .15s}
.pal:hover{transform:translateY(-1px)}
.pal.on{box-shadow:0 0 0 2px var(--bg),0 0 0 4px #fff}
.pal span{position:absolute;left:-4px;right:-4px;bottom:-21px;font-size:11.5px;color:var(--faint);text-align:center;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.pal.on span{color:var(--text);font-weight:600}
.cust{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin-top:6px}
.sw3{border:none;padding:0 0 6px;height:50px;cursor:pointer;color:#fff;font:600 11.5px var(--font);display:flex;align-items:flex-end;justify-content:center;text-shadow:0 1px 3px rgba(0,0,0,.8);box-shadow:inset 0 0 0 1px rgba(255,255,255,.1)}
.sw3.sel{box-shadow:0 0 0 2px var(--bg),0 0 0 4px #fff}
input[type=color]{width:100%;height:42px;border:1px solid var(--line);background:var(--surf2);padding:3px;cursor:pointer}
.posgrid{display:grid;grid-template-columns:repeat(3,1fr);gap:6px;max-width:156px}
.posgrid button{height:30px;border:none;background:var(--surf2);cursor:pointer;position:relative;transition:background .15s}
.posgrid button::after{content:"";position:absolute;width:6px;height:6px;background:var(--faint);left:calc(50% - 3px);top:calc(50% - 3px)}
.posgrid button.on{background:var(--acc)}.posgrid button.on::after{background:#fff}
/* form controls */
input[type=text],input[type=password],select{width:100%;background:rgba(255,255,255,.045);color:var(--text);border:1px solid var(--line);padding:10px 12px;font-family:inherit;font-size:14.5px;transition:border-color .15s,box-shadow .15s}
select{-webkit-appearance:none;appearance:none;padding-right:34px;cursor:pointer;
 background:rgba(255,255,255,.045) url("data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='8'%3E%3Cpath d='M1.5 1.5l4.5 4.5 4.5-4.5' fill='none' stroke='%23a1a1aa' stroke-width='1.6' stroke-linecap='round' stroke-linejoin='round'/%3E%3C/svg%3E") no-repeat right 13px center}
select:hover,input[type=text]:hover,input[type=password]:hover{border-color:var(--line2)}
select:focus,input:focus-visible{outline:none;border-color:rgba(255,122,26,.7);box-shadow:0 0 0 4px rgba(255,90,31,.15)}
option{background:#18181b;color:var(--text)}
.btn{background:var(--surf2);color:var(--text);border:1px solid var(--line);padding:9px 14px;font-family:inherit;font-size:14px;font-weight:550;cursor:pointer;margin-top:10px;transition:background .15s,border-color .15s}
.btn:hover{background:rgba(255,255,255,.1)}
.btn.acc{background:var(--acc);border-color:transparent;color:#fff;box-shadow:none}
.btn.acc:hover{filter:brightness(1.06)}
.btn.warn{border-color:rgba(251,191,36,.5);color:var(--warn);background:rgba(251,191,36,.08)}
#fromBtns .btn{margin:0;font-size:13px;padding:6px 12px}
details summary{cursor:pointer;color:var(--text);font-weight:600;font-size:15px;list-style:none;display:flex;align-items:center;justify-content:space-between;gap:8px}
details summary::-webkit-details-marker{display:none}
details summary::after{content:"";width:8px;height:8px;border-right:2px solid var(--dim);border-bottom:2px solid var(--dim);transform:rotate(45deg) translate(-2px,-2px);transition:transform .2s;flex:none}
details[open]>summary::after{transform:rotate(225deg) translate(-2px,-2px)}
#favTimesWrap summary{font-size:14px;font-weight:500;color:var(--dim);justify-content:flex-start}
.sec{margin-top:26px;padding-top:20px;border-top:1px solid var(--line)}
.sec h3{margin:0 0 4px;font-size:15.5px;font-weight:650;letter-spacing:-.01em;display:flex;align-items:center;gap:8px;flex-wrap:wrap}
.sec h3 b{font-weight:400;font-size:13px;color:var(--faint)!important}
.tag{font-size:11px;font-weight:600;padding:2px 9px}
.tag.now{color:var(--ok);background:rgba(134,239,172,.1)}
.tag.rst{color:var(--warn);background:rgba(251,191,36,.1)}
.box{border:1px solid rgba(251,191,36,.18);background:rgba(251,191,36,.035);padding:14px;margin-top:12px}
.pend{color:var(--warn);font-size:13px;font-weight:600;margin-top:8px}
progress{accent-color:var(--lava);width:100%}
input[type=file]{font-family:inherit;font-size:13.5px;color:var(--dim)}
input[type=file]::file-selector-button{background:var(--surf2);color:var(--text);border:1px solid var(--line);padding:7px 12px;margin-right:10px;font-family:inherit;font-weight:550;cursor:pointer}
/* live view */
#viewCard{padding:14px}
#viewWrap{margin-top:12px!important}
#view{display:block;width:100%;max-height:70vh;object-fit:contain;background:#000;image-rendering:pixelated;box-shadow:0 0 0 1px rgba(255,255,255,.08)}
#viewNote{font-size:12px;color:var(--faint);margin:10px 2px 0!important}
#viewNote:empty{display:none}
#micWarn{background:rgba(251,191,36,.06)}
@media(hover:none){.tab:hover{background:var(--surf2);color:#d4d4d8}.tab.on:hover{background:var(--acc);color:#fff}.pal:hover{transform:none}.btn:hover{background:var(--surf2)}}
/* wider screens: the cards in two columns, then three (on a phone: one, in the same order) */
@media(min-width:900px){
main{max-width:1100px;padding-top:26px;display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);grid-template-areas:"h h" "a b" "a c";grid-template-rows:auto auto 1fr;column-gap:16px;align-items:start}
header{grid-area:h}#colA{grid-area:a}#colB{grid-area:b}#colC{grid-area:c}
/* each column scrolls only until its last card reaches the bottom of the window, then stays (--st is set by the script) */
.col{position:sticky;top:var(--st,0px);align-self:start}
/* the live view stays in sight while the page scrolls (the left column runs the full height) */
#viewCard{position:sticky;top:0;z-index:5;background:#121214;box-shadow:0 -14px 0 var(--bg)}#view{max-height:55vh}}
@media(min-width:1400px){
main{max-width:1660px;grid-template-columns:minmax(0,1.15fr) minmax(0,1fr) minmax(0,1fr);grid-template-areas:"h h h" "a b c";grid-template-rows:auto 1fr}}
/* the live view's effect name (phones only) */
.vctl{display:flex;align-items:center;justify-content:space-between;gap:10px;flex:1;min-width:0}
.vname{display:none;background:none;border:none;padding:0;color:var(--text);font:650 16px/1.2 var(--font);letter-spacing:-.01em;cursor:pointer;text-align:left;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
/* phones: one section at a time, picked from the bar at the bottom; the live view stays at the top */
#tabbar{display:none}
@media(max-width:899px){
main{padding-bottom:calc(84px + env(safe-area-inset-bottom))}
.col{display:contents}
.card[data-tab]{display:none}
main[data-tab=fx] .card[data-tab=fx],main[data-tab=adj] .card[data-tab=adj],main[data-tab=clock] .card[data-tab=clock],main[data-tab=panel] .card[data-tab=panel]{display:block}
#viewCard{position:sticky;top:0;z-index:10;margin:0 -14px 14px;padding:10px 14px;background:#121214;border-width:0 0 1px}
#viewWrap{margin-top:10px!important}
#view{max-height:34vh}
#viewNote{margin-top:6px!important}
.vname{display:block}
main:not([data-tab=adj]) .vname::after{content:"  \203A";color:var(--faint)}
.vctl{flex:none}.vlong{display:none}
#curName{display:none}#adjCard>.row:first-child{justify-content:flex-end}
#tabbar{display:grid;grid-template-columns:repeat(4,1fr);position:fixed;left:0;right:0;bottom:0;z-index:20;background:rgba(9,9,11,.94);-webkit-backdrop-filter:blur(12px);backdrop-filter:blur(12px);border-top:1px solid var(--line2);padding-bottom:env(safe-area-inset-bottom)}
#tabbar button{background:none;border:none;border-top:2px solid transparent;margin-top:-1px;color:var(--faint);font:600 12px/1 var(--font);padding:9px 2px 11px;display:flex;flex-direction:column;align-items:center;gap:5px;cursor:pointer;-webkit-tap-highlight-color:transparent}
#tabbar button.on{color:var(--text);border-top-color:var(--acc)}
#tabbar svg{display:block}}
</style></head><body><main>
<header><div><h1><span class="mark" aria-hidden="true"></span><span class="word">Ambi</span><span id="fwTop"></span></h1><div class="sub" id="size"></div></div>
<button class="sw" id="power" aria-label="Power"><svg width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="square"><path d="M6.2 4.9a7 7 0 1 0 7.6 0"/><path d="M10 2v8"/></svg></button></header>
<div class="col" id="colA">
<div class="card" id="viewCard">
  <div class="row"><button class="vname" id="viewName" title="This effect's settings"></button>
  <div class="vctl"><label style="margin:0;display:block">Live view<span class="vlong"> (what the panel shows)</span></label><button class="sw" id="liveOn" aria-label="Live view"></button></div></div>
  <div id="viewWrap" style="margin-top:12px"><canvas id="view" width="768" height="384"></canvas><div class="note" id="viewNote" style="white-space:nowrap;overflow:hidden;text-overflow:ellipsis"></div></div>
</div>

<div class="card" id="favCard" data-tab="fx">
  <div class="row"><h1 style="font-size:16px">Favourites</h1>
  <div class="row" style="gap:10px"><span class="sub">Cycle through</span><button class="sw" id="cycleOn" aria-label="Cycle through favourites"></button></div></div>
  <div class="note" id="favEmpty">No favourites yet. Pick an effect below and press <b>&#9734; Add to favourites</b>.</div>
  <div class="tabs" id="favTabs" style="margin-top:12px"></div>
  <div id="cycleOpts">
  <div class="row" style="margin-top:14px"><label style="margin:0">Shuffle (random order)</label><button class="sw" id="shuffle" aria-label="Shuffle"></button></div>
  <div class="note" id="cycleNote"></div></div>
  <details id="favTimesWrap" style="margin-top:12px"><summary>Time on each favourite</summary><div id="favTimes"></div></details>
</div>

<div class="card" id="groups" data-tab="fx"></div>

</div>
<div class="col" id="colB">
<div class="card" id="adjCard" data-tab="adj">
  <div class="row" style="margin-bottom:14px;gap:8px"><b id="curName" style="font-size:16px"></b>
  <div class="row" style="gap:8px"><select id="favSel" aria-label="Time when cycling" style="width:auto;padding:7px 8px;font-size:14px"></select>
  <button class="btn" id="favBtn" style="margin:0"></button></div></div>
  <div id="micWarn" style="display:none;border:1px solid #ffc65a;border-radius:10px;padding:10px 12px;margin-bottom:12px;color:#ffc65a;font-size:13px">
  <span id="micWarnT"></span>
  <button class="btn warn" id="micWarnB" style="margin-top:8px">Turn the microphone on</button></div>
  <div id="globeWrap">
  <label style="margin-top:0">Body</label>
  <select id="gbody"><option value="0">Earth</option><option value="1">Moon</option><option value="2">Mars</option><option value="3">Jupiter</option>
  <option value="4">Saturn</option><option value="5">Neptune</option><option value="6">Sun</option><option value="7">Black hole</option><option value="8">Cycle through all</option></select>
  <div id="gCycWrap"><label>Time on each</label>
  <select id="gcyc"><option value="0">30 seconds</option><option value="1">1 minute</option><option value="2">2 minutes</option><option value="3">5 minutes</option><option value="4">10 minutes</option></select>
  <label>Settings for</label>
  <select id="gfor"><option value="0">Earth</option><option value="1">Moon</option><option value="2">Mars</option><option value="3">Jupiter</option><option value="4">Saturn</option><option value="5">Neptune</option><option value="6">Sun</option><option value="7">Black hole</option></select></div>
  <div id="gLightWrap"><label>Lighting</label>
  <select id="glight"><option value="0">Fully lit</option><option value="1">Half lit</option><option value="2">Crescent</option><option value="3">Night side</option></select></div>
  <div id="gBhColWrap"><label>Disc colour</label>
  <select id="gbhcol"><option value="0">Orange</option><option value="1">White-hot</option><option value="2">Blue</option><option value="3">Red</option></select></div>
  <div id="gSunColWrap"><label>Colour</label>
  <select id="gsuncol"><option value="0">Yellow</option><option value="1">White</option><option value="2">Orange</option><option value="3">Red dwarf</option></select></div>
  <div id="gMoonWrap"><label>Phase</label>
  <select id="gmoon"><option value="0">New</option><option value="13">Waxing crescent</option><option value="25">First quarter</option><option value="38">Waxing gibbous</option><option value="50">Full</option><option value="63">Waning gibbous</option><option value="75">Last quarter</option><option value="88">Waning crescent</option></select></div>
  <div id="gAWrap"><label><span id="gAL"></span> <b id="gAV"></b></label><input type="range" id="ga" min="0" max="100"></div>
  <div id="gBWrap"><label><span id="gBL"></span> <b id="gBV"></b></label><input type="range" id="gb" min="0" max="100"></div>
  <div class="row" id="gCityWrap" style="margin-top:14px"><label style="margin:0">City lights (night side)</label><button class="sw" id="gcity" aria-label="City lights"></button></div>
  <div class="row" id="gFlagWrap" style="margin-top:14px"><label style="margin:0" id="gFlagL"></label><button class="sw" id="gflag" aria-label="Option"></button></div>
  <label>Rotation <b id="grotV"></b></label><input type="range" id="grot" min="0" max="100">
  <div class="row" style="margin-top:14px"><label style="margin:0">Stars behind</label><button class="sw" id="gstars" aria-label="Stars"></button></div>
  </div>
  <div id="colourWrap">
  <label>Colours <b id="palName"></b></label>
  <div class="palwrap"><div class="pals" id="pals"></div><div class="pals pals2" id="pals2"></div></div>
  <div id="custWrap">
  <div class="cust">
    <button class="sw3" id="cs0"></button><button class="sw3" id="cs1"></button><button class="sw3" id="cs2"></button><button class="sw3" id="cs3"></button>
  </div>
  <div class="hsv">
    <label>Hue <b id="hueV"></b></label><input type="range" id="hue" min="0" max="360">
    <label>Saturation <b id="satV"></b></label><input type="range" id="sat" min="0" max="100">
    <label>Brightness <b id="valV"></b></label><input type="range" id="val" min="0" max="100">
  </div>
  </div>
  <div id="fromWrap" style="margin-top:10px"><div class="note" style="margin-top:0">Start from a palette (then adjust the colours above):</div>
  <div class="bar" id="fromBtns" style="display:flex;flex-wrap:wrap;gap:6px;margin-top:6px"></div></div>
  </div>
  <div id="speedWrap"><label>Speed <b id="speedV"></b></label>
  <input type="range" id="speed" min="0" max="100"></div>
  <div id="amtWrap"><label><span id="amtL"></span> <b id="amountV"></b></label>
  <input type="range" id="amount" min="0" max="100"><select id="amountSel"></select>
  <div class="row" id="subWrap" style="margin-top:10px;gap:8px"><label style="margin:0">Cycle through these</label>
  <select id="subSel" style="width:auto;padding:7px 8px;font-size:14px"></select></div>
  <div class="note" id="subNote"></div></div>
  <div class="row" id="tog2Wrap" style="margin-top:14px"><label style="margin:0" id="tog2L"></label><button class="sw" id="tog2" aria-label="Toggle"></button></div>
  <div class="row" id="tog3Wrap" style="margin-top:14px"><label style="margin:0" id="tog3L"></label><button class="sw" id="tog3" aria-label="Toggle"></button></div>
  <div class="row" id="tog4Wrap" style="margin-top:14px"><label style="margin:0" id="tog4L"></label><button class="sw" id="tog4" aria-label="Toggle"></button></div>
  <div class="row" id="togWrap" style="margin-top:14px"><label style="margin:0" id="togL"></label><button class="sw" id="tog" aria-label="Toggle"></button></div>
  <div id="amt2Wrap"><label><span id="amt2L"></span> <b id="amount2V"></b></label>
  <input type="range" id="amount2" min="0" max="100"><select id="amount2Sel"></select></div>
  <div id="amt3Wrap"><label><span id="amt3L"></span> <b id="amount3V"></b></label>
  <input type="range" id="amount3" min="0" max="100"><select id="amount3Sel"></select></div>
  <div id="textWrap"><label id="textL"></label>
  <input type="text" id="msgText" maxlength="160" style="width:100%;box-sizing:border-box" placeholder="Type a message"></div>
  <div id="amt4Wrap"><label><span id="amt4L"></span> <b id="amount4V"></b></label>
  <input type="range" id="amount4" min="0" max="100"><select id="amount4Sel"></select></div>
  <div class="row" id="reactWrap" style="margin-top:14px"><label style="margin:0">React to sound</label><button class="sw" id="react" aria-label="React to sound"></button></div>
  <button class="btn" id="restartBtn" style="margin-top:14px" title="Clear the effect and start it again from the beginning">Reset</button>
</div>

</div>
<div class="col" id="colC">
<div class="card" data-tab="panel">
  <label>Brightness <b id="brightV"></b></label>
  <input type="range" id="brightness" min="1" max="100">
  <label for="lightSensor">Adjust brightness to room light <b id="lightReading"></b></label>
  <select id="lightSensor"><option value="0">Off</option><option value="1">BH1750</option><option value="2">VEML7700</option></select>
  <label>Power supply <b id="powerNow"></b></label>
  <select id="psu"><option value="2">2 A</option><option value="3">3 A</option><option value="4">4 A</option><option value="5">5 A</option>
  <option value="6">6 A</option><option value="8">8 A</option><option value="10">10 A</option><option value="0">No limit</option></select>
  <div class="row" style="margin-top:14px"><label style="margin:0">Enable microphone</label><button class="sw" id="mic" aria-label="Enable microphone"></button></div>
  <label for="meterMic">Microphone source</label><select id="meterMic"><option value="0">Onboard stereo microphones</option><option value="1">PCB Artists I²C decibel meter</option></select>
  <div class="note" id="micNote"></div>
  <div id="clapWrap"><label>Two claps (in a quiet room)</label>
  <select id="clap"><option value="0">Do nothing</option><option value="1">Turn the panel on or off</option><option value="2">Next effect</option></select></div>
  <div class="row" id="autoRow" style="margin-top:14px"><label style="margin:0">Auto-orient (IMU)</label><button class="sw" id="autoRotate" aria-label="Auto-orient"></button></div>
  <label>Orientation</label>
  <select id="rotation">
    <option value="1">Vertical</option><option value="3">Vertical (flipped)</option>
    <option value="0">Horizontal</option><option value="2">Horizontal (flipped)</option>
  </select>
  <div class="note" id="imuNote"></div>
  <details id="buttonMap" hidden><summary>Button wiring</summary>
  <label for="wifiPin">WiFi button</label><select id="wifiPin"></select>
  <label for="brightPin">Brightness button</label><select id="brightPin"></select>
  <label for="actionPin">Third button</label><select id="actionPin"></select>
  <button class="btn" id="applyPins">Apply button pins</button><div class="note" id="pinResult"></div></details>
  <label>Third button: press</label><select id="btn3"></select>
  <label>Third button: hold</label><select id="btn3h"></select>
  <div class="note">The WiFi button shows how to reach this page (hold 3 s: WiFi on or off). The brightness button steps 25, 50, 75, 100 % (hold: panel on or off).</div>
</div>

<div class="card" data-tab="clock">
  <div class="row"><label style="margin:0">Clock</label><button class="sw" id="clockOn" aria-label="Clock"></button></div>
  <div id="clockOpts">
  <label>Position</label>
  <div class="posgrid" id="clockPos"></div>
  <label>Size</label>
  <select id="clockSize"><option value="0">Small</option><option value="1">Medium</option><option value="2">Large</option><option value="3">XL (as big as fits)</option></select>
  <label>Font</label>
  <select id="clockFont"><option value="1">Smooth bold</option><option value="2">Smooth regular</option><option value="3">Smooth mono</option><option value="0">Pixel</option></select>
  <label>Layout</label>
  <select id="clockStack"><option value="0">Across (12:34)</option><option value="1">Stacked (one digit per row)</option><option value="2">2 x 2 (hours over minutes)</option></select>
  <label>Format</label>
  <select id="clock24"><option value="1">24 hour</option><option value="0">12 hour</option></select>
  <div class="row" id="ampmRow" style="margin-top:14px"><label style="margin:0">Show AM / PM</label><button class="sw" id="clockAmPm" aria-label="AM PM"></button></div>
  <div class="row" style="margin-top:14px"><label style="margin:0">Show the date</label><button class="sw" id="clockDateOn" aria-label="Show the date"></button></div>
  <div id="dateStyleWrap"><label>Date style</label>
  <select id="clockDate"><option value="1">Day and date (SAT 5 DEC)</option><option value="2">Date (5 DEC)</option><option value="3">Numbers, day first (5/12)</option><option value="4">Numbers, month first (12/5)</option></select></div>
  <div class="row" style="margin-top:14px"><label style="margin:0">Blinking colon</label><button class="sw" id="clockBlink" aria-label="Blinking colon"></button></div>
  <div class="row" style="margin-top:14px"><label style="margin:0">Border</label><button class="sw" id="clockBorder" aria-label="Border"></button></div>
  <label>Colours</label>
  <div class="cust" style="grid-template-columns:repeat(2,1fr)"><button class="sw3" id="ks0">Digits</button><button class="sw3" id="ks1">Border</button></div>
  <div class="hsv">
    <label>Hue <b id="khueV"></b></label><input type="range" id="khue" min="0" max="360">
    <label>Saturation <b id="ksatV"></b></label><input type="range" id="ksat" min="0" max="100">
    <label>Brightness <b id="kvalV"></b></label><input type="range" id="kval" min="0" max="100">
  </div>
  <label>Time zone</label>
  <select id="tz"></select>
  <label>Clock brightness <b id="clockBrightV"></b></label>
  <input type="range" id="clockBright" min="5" max="100">
  <div class="sub" id="clockNote"></div>
  </div>
</div>

<div class="card" data-tab="panel"><details><summary>Setup: WiFi, motion sensor, colours, panel</summary>
  <div class="note">Firmware version <b id="fwVer" style="color:var(--text)"></b></div>
  <div class="note" id="status"></div>

  <div class="sec"><h3>WiFi <span class="tag rst">restarts when saved</span> <b id="wifiState" style="font-weight:400;color:var(--dim)"></b></h3>
  <button class="btn" id="scanBtn">Find networks</button>
  <div id="scanList" style="display:grid;gap:6px;margin-top:8px"></div>
  <input type="text" id="ssid" placeholder="Network name (empty = access point only)" autocomplete="off" style="margin-top:8px">
  <input type="password" id="pass" placeholder="Password" style="margin-top:8px">
  <button class="btn acc" id="wifiSave">Save and restart</button>
  <div class="note">After restarting it joins this network: open http://ambi.local. If it can't connect it goes back to its own Ambi network.</div>
  <label for="webOutput">Display output while using this page</label>
  <select id="webOutput"><option value="0">Normal</option><option value="1">Lower panel clock (5 MHz)</option><option value="2">Pause panel output</option></select>
  <div class="note">Normal output resumes after five seconds without interaction. The live preview continues while the panel is paused.</div>
  <label>WiFi at power-up <span class="tag rst" style="margin-left:6px">from the next restart</span></label>
  <select id="wod"><option value="0">Always on</option><option value="1">Off until the WiFi button is held for 3 s</option></select>
  <div class="note">Hold the WiFi button for 3 s at any time to turn WiFi on or off (an icon on the panel confirms). In "off until held" mode it also turns itself off after 10 minutes without anyone using this page. The clock keeps time from the board's clock chip while WiFi is off.</div></div>

  <div class="sec"><h3>Weather <span class="tag now">applies instantly</span></h3>
  <div class="note" id="wState"></div>
  <div style="display:flex;gap:8px;margin-top:8px"><input type="text" id="wQuery" placeholder="Town or city" autocomplete="off"><button class="btn" id="wSearch" style="margin-top:0">Search</button></div>
  <div id="wResults" style="display:flex;flex-wrap:wrap;gap:6px;margin-top:6px"></div>
  <label>Temperature</label>
  <select id="wunit"><option value="0">°C</option><option value="1">°F</option></select>
  <div class="note">Uses Open-Meteo (free, no account). The town search runs from this phone or computer, so it needs internet here; the panel then fetches the weather for that place every 15 minutes while the Weather effect is showing.</div></div>

  <div class="sec"><h3>Motion sensor <span class="tag now">applies instantly</span> <b id="imuState" style="font-weight:400;color:var(--dim)"></b></h3>
  <label>Sensor sees <b id="sensed"></b></label>
  <label>Auto-orient correction</label>
  <select id="ioff"><option value="0">None</option><option value="1">Turn 90°</option><option value="2">Turn 180°</option><option value="3">Turn 270°</option></select>
  <div class="note">Works without calibration. If auto-orient is ever a quarter or half turn out, pick the correction that makes "Sensor sees" match how the panel is standing.</div></div>

  <div class="sec"><h3>Colour fixes <span class="tag now">applies instantly</span></h3>
  <label>Colour order</label>
  <select id="corder"><option value="0">RGB (standard)</option><option value="1">RBG</option><option value="2">GRB</option>
  <option value="3">GBR</option><option value="4">BRG</option><option value="5">BGR</option></select>
  <div class="note">Show the Test pattern effect (Bars + ramps). Pick the order that makes the bars red, green, blue, white.</div>
  <label>Red level <b id="lvrV"></b></label><input type="range" id="lvr" min="0" max="100">
  <label>Green level <b id="lvgV"></b></label><input type="range" id="lvg" min="0" max="100">
  <label>Blue level <b id="lvbV"></b></label><input type="range" id="lvb" min="0" max="100">
  <div class="note">If white looks tinted, lower the colours that are too strong (Test pattern, Full white).</div></div>

  <div class="sec"><h3>Firmware update <span class="tag rst">restarts when done</span></h3>
  <div class="note">Running version <b id="fwVer2" style="color:var(--text)"></b>. Choose a Ambi .bin file (the app file, Ambi.bin) to update over WiFi. Your settings are kept. If the upload fails, the current version keeps running.</div>
  <input type="file" id="otaFile" accept=".bin" style="margin-top:8px;color:var(--dim)">
  <input type="password" id="otaKey" placeholder="Update password" style="margin-top:8px">
  <button class="btn acc" id="otaGo">Update firmware</button>
  <progress id="otaProg" max="100" value="0" style="width:100%;margin-top:8px" hidden></progress>
  <div class="note" id="otaMsg"></div>
  <label style="margin-top:16px">Update password <b id="otaPwState"></b></label>
  <input type="password" id="pwOld" placeholder="Current password" style="margin-top:4px">
  <input type="password" id="pwNew" placeholder="New password (empty = no password)" style="margin-top:8px">
  <button class="btn" id="pwSave">Save password</button>
  <div class="note" id="pwMsg">Anyone on your WiFi can update the panel unless a password is set. It can also be set in the flasher.</div></div>

  <div class="sec"><h3>Panel hardware <span class="tag rst">needs a restart</span></h3>
  <div class="box">
  <label style="margin-top:0">Panel size (pixels, one panel)</label>
  <select id="panel" class="hwsel"><option value="0">64 × 32</option><option value="1">80 × 40</option><option value="2">64 × 64</option>
  <option value="3">96 × 48</option><option value="4">128 × 32</option><option value="5">128 × 64</option></select>
  <label>Panels side by side <b id="chainV"></b></label><input type="range" id="chain" class="hwsel" min="1" max="2" step="1">
  <div class="note" id="sizeNote"></div>
  <label>Panel driver chip</label>
  <select id="driver" class="hwsel"><option value="0">Generic (shift register)</option><option value="1">FM6126A</option><option value="2">ICN2038S</option>
  <option value="3">FM6124</option><option value="4">MBI5124</option><option value="5">DP3246</option></select>
  <label>Clock phase</label>
  <select id="clkphase" class="hwsel"><option value="0">Normal</option><option value="1">Inverted (image shifted by one pixel)</option></select>
  <label>Colour depth</label>
  <select id="depth" class="hwsel"><option value="0">Auto: most colour bits that fit with two buffers</option><option value="2">12-bit, one buffer (smoothest colour)</option><option value="1">8-bit, two buffers</option></select>
  <div class="note" id="depthNote"></div>
  <label>Panel clock</label>
  <select id="clk" class="hwsel"><option value="0">20 MHz (faster refresh)</option><option value="1">10 MHz (try if you see glitches or sparkles)</option></select>
  <label>Refresh rate</label>
  <select id="refresh" class="hwsel"><option value="0">Normal (60 Hz or more, brightest, smoothest darks)</option><option value="1">High (120 Hz or more, a little dimmer)</option><option value="2">Camera (240 Hz or more, about half as bright, less flicker on video)</option><option value="4">Maximum, full colour depth (about 500 Hz, about a fifth as bright)</option><option value="3">Maximum, 8-bit colour (about 700 Hz, about a quarter as bright)</option></select>
  <label>Latch blanking</label>
  <select id="blank" class="hwsel"><option value="1">1 clock (brightest, may ghost)</option><option value="2">2 clocks (bright, the default)</option><option value="4">4 clocks</option><option value="0">Library standard (8 at 20 MHz, 4 at 10 MHz; dimmest, safest)</option></select>
  <div class="note">How long the LEDs go dark around each row change. Shorter keeps them lit more of the time: about 11% brighter at 2 clocks than the library standard, with no loss of colour depth. If you see faint copies of rows above or below bright areas, choose a longer one.</div>
  <div class="pend" id="hwPend" hidden>Not applied yet: press Apply and restart.</div>
  <button class="btn" id="hwSave">Apply and restart</button>
  <div class="note">These change how the panel is driven, so the board restarts (about 5 s) to use them. Nothing else here needs a restart.</div>
  </div></div>
</details></div>
</div>
</main>
<nav id="tabbar">
<button data-t="fx"><svg width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8"><rect x="2.5" y="2.5" width="6" height="6"/><rect x="11.5" y="2.5" width="6" height="6"/><rect x="2.5" y="11.5" width="6" height="6"/><rect x="11.5" y="11.5" width="6" height="6"/></svg>Effects</button>
<button data-t="adj"><svg width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8"><path d="M2 5h16M2 10h16M2 15h16"/><rect x="5" y="3" width="3" height="4" fill="currentColor"/><rect x="12" y="8" width="3" height="4" fill="currentColor"/><rect x="7" y="13" width="3" height="4" fill="currentColor"/></svg>Adjust</button>
<button data-t="clock"><svg width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8"><circle cx="10" cy="10" r="7.5"/><path d="M10 5.5V10l3 2"/></svg>Clock</button>
<button data-t="panel"><svg width="20" height="20" viewBox="0 0 20 20" fill="none" stroke="currentColor" stroke-width="1.8"><rect x="2" y="4.5" width="16" height="11"/><path d="M6 18.5h8"/></svg>Panel</button>
</nav>
<script src="/modes.js"></script>
<script>
// MODES (each effect's settings card, by effect slot) and GROUPS (the rows of tabs) come from /modes.js,
// which the panel builds from the effects in its firmware (src/effects/*.cpp)
const TIMEZONES=['Sydney / Melbourne','Brisbane','Adelaide','Darwin','Perth','Auckland','Tokyo','Singapore / HK','India','London','Paris / Berlin','New York','Chicago','Denver','Los Angeles','UTC'];
let S=null,timers={},hwDirty=false,custPick=null,clockPick=null;
const $=id=>document.getElementById(id);
let lastInteraction=-Infinity;
function noteInteraction(e){
 if(!e.isTrusted||document.hidden||!S?.webOutput||performance.now()-lastInteraction<1000)return;
 lastInteraction=performance.now();
 fetch('/api/interact',{method:'POST'}).catch(()=>{});
}
for(const event of ['pointerdown','input','keydown','wheel','touchmove','click'])
 document.addEventListener(event,noteInteraction,{passive:true,capture:true});
function send(q){return fetch('/api/set?'+new URLSearchParams(q)).then(r=>r.json()).then(s=>{S=s;render()}).catch(()=>{})}
const lastSent={};
function later(k,q){const now=Date.now();clearTimeout(timers[k]);
 if(!lastSent[k]||now-lastSent[k]>=100){lastSent[k]=now;send(q);}
 else timers[k]=setTimeout(()=>{lastSent[k]=Date.now();send(q)},100-(now-lastSent[k]));}
function amt2Txt(v){const M=MODES[S.mode],C=M.amt2Count,O=M.amt2Opts;if(O)return O[Math.round(v/100*(O.length-1))];return C?String(Math.round(C[0]+(C[1]-C[0])*v/100)):v+'%'}
function amtTxt(v){const O=MODES[S.mode].amtOpts,C=MODES[S.mode].amtCount;if(O)return O[Math.round(v/100*(O.length-1))];if(C)return String(Math.round(C[0]+(C[1]-C[0])*v/100));return MODES[S.mode].amtPx?(1+Math.round(v/100*7))+'×'+(1+Math.round(v/100*7))+' px':v+'%'}
// Settings that are really a choice of a few (a pattern, a shape, a count) show as dropdowns. Their
// value is still 0..100: choice i of n is sent as i*100/(n-1), which the effect rounds back to i.
function choices(M,k){
 if(k=='amount'){if(M.amtOpts)return M.amtOpts;if(M.amtPx)return [1,2,3,4,5,6,7,8].map(n=>n+'×'+n+' px');return null}
 if(k=='amount3')return M.amt3Opts||null;
 if(k=='amount4')return M.amt4Opts||null;
 if(M.amt2Opts)return M.amt2Opts;
 const C=M.amt2Count;if(C&&C[1]-C[0]<=12)return Array.from({length:C[1]-C[0]+1},(_,i)=>String(C[0]+i));
 return null}
// A card can show a setting only while others are set a certain way: amt3If:[['amount2',0]] shows amt3
// only while amount2 is on its first choice. Each condition is [setting, choice or list of choices];
// a dropdown is compared by its choice number, a switch (flag, flag2, flag3) as 0 or 1. All must hold.
function shown(M,f){const C=M[f+'If'];if(!C)return true;const m=S.mode;
 return C.every(([k,v])=>{let x;if(k.startsWith('flag'))x=S[k]&&S[k][m]?1:0;
  else{const O=choices(M,k);x=O?Math.round(S[k][m]/100*(O.length-1)):S[k][m]}
  return Array.isArray(v)?v.includes(x):x==v})}
function renderChoice(M,k,v){const O=choices(M,k),sel=$(k+'Sel'),rng=$(k);
 rng.style.display=O?'none':'';sel.style.display=O?'':'none';$(k+'V').style.display=O?'none':'';
 if(!O)return;
 const sig=O.join('|');if(sel.dataset.sig!=sig){sel.dataset.sig=sig;sel.innerHTML='';
  O.forEach((t,i)=>{const o=document.createElement('option');o.value=i;o.textContent=t;sel.appendChild(o)})}
 if(document.activeElement!==sel)sel.value=Math.round(v/100*(O.length-1))}
$('msgText').oninput=e=>{clearTimeout(timers.msg);timers.msg=setTimeout(()=>send({msg:e.target.value}),600)};  // once typing pauses: each change is saved to flash
for(const k of ['amount','amount2','amount3','amount4'])$(k+'Sel').onchange=e=>{const n=$(k+'Sel').options.length;send({[k]:Math.round(e.target.value*100/Math.max(1,n-1))})};
// cycling through the first setting's choices
function subChoices(M){const O=choices(M,'amount');if(!O||O.length<2)return null;
 const idx=O.map((t,i)=>i);return {O,idx}}
function renderSub(M,m){const C=subChoices(M),sel=$('subSel');
 $('subWrap').style.display=C?'':'none';$('subNote').style.display=C?'':'none';if(!C)return;
 if(!sel.options.length)['Off'].concat(FAV_TIMES.slice(1).map(t=>t+' each')).forEach((t,i)=>{const o=document.createElement('option');o.value=i;o.textContent=t;sel.appendChild(o)});
 if(document.activeElement!==sel)sel.value=S.sub[m]||0;
 $('subNote').textContent=S.sub[m]&&S.subNow>=0?'Showing now: '+C.O[S.subNow]+'. The choice above is where it starts.':'';}
$('subSel').onchange=e=>{const M=MODES[S.mode],C=subChoices(M);if(!C)return;
 send({sub:e.target.value,subN:C.O.length,subMask:C.idx.reduce((a,i)=>a|(1<<i),0)})};
function speedTxt(v){const m=Math.pow(10,(v-50)/50);return m.toFixed(m<1?2:1).replace(/\.?0+$/,'')+'x'}
// Globe: body dropdown and the settings that apply to that body
const G_BODIES=['Earth','Moon','Mars','Jupiter','Saturn','Neptune','Sun'];
const G_A={0:'Pole towards you',1:'Phase',4:'Ring tilt',6:'Activity',7:'View tilt'},G_B={6:'Eruptions',7:'Disc size'},G_FLAG={0:'Atmosphere glow',1:"Today's phase",3:'Great Red Spot',5:'Cloud streaks',7:'Doppler beaming (one side brighter)'};
const G_CYCLE=8;
function gEdit(){const g=S.globe;return g.body<G_CYCLE?g.body:+$('gfor').value}
function moonTxt(v){const p=v/100;const n=['New','Waxing crescent','First quarter','Waxing gibbous','Full','Waning gibbous','Last quarter','Waning crescent'];return n[Math.round(p*8)%8]}
function renderGlobe(){
 const g=S.globe,k=gEdit();
 if(document.activeElement!==$('gbody'))$('gbody').value=g.body;
 $('gCycWrap').style.display=g.body==G_CYCLE?'':'none';
 if(document.activeElement!==$('gcyc'))$('gcyc').value=g.cyc;
 const todayMoon=k==1&&g.flag[1]&&g.moon>=0;
 $('gLightWrap').style.display=(k!=1&&k!=6&&k!=7)?'':'none';
 $('gSunColWrap').style.display=k==6?'':'none';
 $('gBhColWrap').style.display=k==7?'':'none';
 if(document.activeElement!==$('gbhcol'))$('gbhcol').value=g.light[7];
 $('gCityWrap').style.display=k==0?'':'none';$('gcity').classList.toggle('on',!!g.city);
 if(document.activeElement!==$('glight'))$('glight').value=g.light[k];
 if(document.activeElement!==$('gsuncol'))$('gsuncol').value=g.light[6];
 $('gAWrap').style.display=G_A[k]&&k!=1?'':'none';
 $('gMoonWrap').style.display=k==1&&!todayMoon?'':'none';
 if(document.activeElement!==$('gmoon'))$('gmoon').value=[0,13,25,38,50,63,75,88][Math.round(g.a[1]/12.5)%8];$('gAL').textContent=G_A[k]||'';
 if(document.activeElement!==$('ga'))$('ga').value=g.a[k];
 $('gAV').textContent=k==0?(g.a[k]==50?'0° (equator)':Math.abs(Math.round((g.a[k]-50)*1.8))+'° '+(g.a[k]>50?'N':'S')):k==1?moonTxt(g.a[k]):k==4?Math.round(3+27*g.a[k]/100)+'°':k==7?Math.round(2+29*g.a[k]/100)+'°':g.a[k]+'%';
 $('gBWrap').style.display=G_B[k]?'':'none';$('gBL').textContent=G_B[k]||'';
 if(document.activeElement!==$('gb'))$('gb').value=g.b[k];$('gBV').textContent=k==7?g.b[k]+'%':g.b[k]?g.b[k]+'%':'None';
 $('gFlagWrap').style.display=G_FLAG[k]?'':'none';$('gFlagL').textContent=G_FLAG[k]||'';
 $('gflag').classList.toggle('on',!!g.flag[k]);
 if(document.activeElement!==$('grot'))$('grot').value=g.rot[k];$('grotV').textContent=g.rot[k]+'%';
 $('gstars').classList.toggle('on',!!g.stars);
 if(k==1&&todayMoon)$('gFlagL').textContent="Today's phase ("+moonTxt(g.moon*100)+')';
}
function render(){
 const m=S.mode,M=MODES[m];
 $('size').textContent=(S.panel?S.size+' px':'Panel failed to start: check Setup > Panel hardware');
 $('webOutput').value=S.webOutput;
 $('fwVer').textContent=S.fw;$('fwVer2').textContent=S.fw;
 $('otaKey').style.display=S.wifi.otapw?'':'none';$('pwOld').style.display=S.wifi.otapw?'':'none';
 $('otaPwState').textContent=S.wifi.otapw?'set':'not set';
 $('fwTop').textContent='v'+S.fw;
 $('power').classList.toggle('on',S.on);
 tabBtns.forEach((b,i)=>{b.classList.toggle('on',i==m);b.classList.toggle('fav',!!S.fav[i])});
 renderFavs();
 $('pals').innerHTML='';$('pals2').innerHTML='';
 M.pals.forEach((p,i)=>{const d=document.createElement('div');d.className='pal'+(i==S.palette[m]?' on':'');
  d.style.background=`linear-gradient(135deg,${p[1]},${p[2]})`;d.innerHTML=`<span>${p[0]}</span>`;
  d.onclick=()=>send({palette:i});$('pals').appendChild(d)});
 const cc=S.custom[m],hx=k=>'#'+cc.substr(k*6,6),NP=M.pals.length,isC=S.palette[m]==NP;
 {const d=document.createElement('div');d.className='pal'+(isC?' on':'');
  d.style.background=`linear-gradient(135deg,#000,${hx(0)} 15%,${hx(1)} 55%,${hx(2)})`;d.innerHTML='<span>Custom</span>';
  d.onclick=()=>send({palette:NP});$('pals2').appendChild(d)}
 {const extra=[['Rainbow','linear-gradient(90deg,#f33,#fc3,#3d6,#3cf,#66f,#f3c)'],
   ['Cycle palettes','linear-gradient(90deg,'+M.pals.map(p=>p[2]).join(',')+')']];
  extra.forEach(([nm,bg],k)=>{const d=document.createElement('div');d.className='pal'+(S.palette[m]==NP+1+k?' on':'');
   d.style.background=bg;d.innerHTML=`<span>${nm}</span>`;d.onclick=()=>send({palette:NP+1+k});$('pals2').appendChild(d)})}
 $('palName').textContent=isC?'Custom':S.palette[m]==NP+1?'Rainbow (hues slowly turning)':S.palette[m]==NP+2?'Cycle palettes (each in turn)':M.pals[S.palette[m]][0];
 $('custWrap').style.display=isC?'':'none';
 $('fromWrap').style.display=isC?'':'none';
 if(isC){const fb=$('fromBtns');fb.innerHTML='';M.pals.forEach((pp,i)=>{const b=document.createElement('button');b.className='btn';b.style.marginTop='0';
  b.textContent=pp[0];b.onclick=()=>{send({customFrom:i});setTimeout(()=>fetch('/api/state').then(r=>r.json()).then(s=>{S=s;render()}),400)};fb.appendChild(b)});}
 if(isC){const CN=M.cc||M.cl||['Dark','Middle','Bright'];$('cs3').style.display=CN.length>3?'':'none';$('custWrap').querySelector('.cust').style.gridTemplateColumns=`repeat(${CN.length>3?4:3},1fr)`;
  for(let k=0;k<CN.length&&k<4;k++)$('cs'+k).textContent=CN[k];custPick.refresh();}
 $('speedWrap').style.display=M.noSpeed?'none':'';
 $('globeWrap').style.display=M.globe?'':'none';$('colourWrap').style.display=M.globe?'none':'';
 if(M.globe)renderGlobe();
 $('amtWrap').style.display=M.hideAmt||!shown(M,'amt')?'none':'';
 $('amtL').textContent=M.amt;
 {const MI=S.mic||{on:0,ok:0};
  $('mic').classList.toggle('on',!!MI.on);
  $('micNote').textContent=!MI.on?'Nothing is listening. The sound effects need it on.':(MI.ok?'Sound is processed locally on the panel and is not stored.':'On, but no microphone answered on this board.');
  $('meterMic').value=S.meterMic;
  $('meterMic').options[0].disabled=!S.hasCodec;
  if(S.meterMic&&MI.on&&MI.ok)$('micNote').textContent=S.decibels+' dB. Supports VU meters and loudness reactions. Waveform, spectrum, pitch, and clap detection require sampled audio.';
  const wants=!!M.sound||(!!S.react[m]&&!M.clock&&!M.globe);
  const levelOnly=MI.on&&MI.ok&&S.meterMic&&M.sound&&M.name!='VU meters';
  const need=levelOnly||(wants&&!(MI.on&&MI.ok));
  $('micWarn').style.display=need?'':'none';
  $('clapWrap').style.display=MI.on&&!S.meterMic?'':'none';
  if(document.activeElement!==$('clap'))$('clap').value=MI.clap||0;
  if(S.btn3){if(document.activeElement!==$('btn3'))$('btn3').value=S.btn3[0];if(document.activeElement!==$('btn3h'))$('btn3h').value=S.btn3[1];}
  if(need){const what=M.sound?'This effect reacts to sound':'React to sound is on';
   $('micWarnT').textContent=levelOnly?'This effect needs sampled audio. The I²C meter supplies loudness for VU meters and React to sound.':!MI.on?what+', but the microphone is off.':what+', but no microphone was found on this board.';
   $('micWarnB').style.display=MI.on?'none':'';}}
 $('micState').textContent=!(S.mic&&S.mic.on)?'(turn it on under Brightness)':(S.mic.ok?'':'(none found on this board)');
 $('netState').textContent=S.weather.online?'':'(connect the panel to your WiFi in Setup)';
 $('amt2Wrap').style.display=M.amt2&&shown(M,'amt2')?'':'none';
 $('togWrap').style.display=M.tog?'':'none';
 $('tog2Wrap').style.display=M.tog2?'':'none';
 $('tog3Wrap').style.display=M.tog3?'':'none';
 if(M.tog3){$('tog3L').textContent=M.tog3;$('tog3').classList.toggle('on',!!S.flag2[m]);}
 $('tog4Wrap').style.display=M.tog4?'':'none';
 if(M.tog4){$('tog4L').textContent=M.tog4;$('tog4').classList.toggle('on',!!(S.flag3&&S.flag3[m]));}
 const canReact=!M.sound&&!M.clock&&!M.globe;
 $('reactWrap').style.display=canReact?'':'none';
 $('react').classList.toggle('on',!!S.react[m]);
 $('clockState').textContent=S.clock.synced?'':'(waiting for the time)';
 if(M.tog2){$('tog2L').textContent=M.tog2;$('tog2').classList.toggle('on',!!S.flag[m]);}
 if(M.tog){$('togL').textContent=M.tog;$('tog').classList.toggle('on',S.amount2[m]>=50);}
 if(M.amt2){$('amt2L').textContent=M.amt2;
  if(document.activeElement!==$('amount2'))$('amount2').value=S.amount2[m];
  $('amount2V').textContent=amt2Txt($('amount2').value);}
 if(document.activeElement!==$('speed'))$('speed').value=S.speed[m];
 if(document.activeElement!==$('amount'))$('amount').value=S.amount[m];
 if(document.activeElement!==$('brightness'))$('brightness').value=S.brightness;
 $('buttonMap').hidden=!S.buttonPins;
 if(S.buttonPins&&!$('buttonMap').open)pinIds.forEach((id,i)=>$(id).value=S.buttonPins[i]);
 $('lightSensor').value=S.lightSensor;
 $('lightReading').textContent=!S.lightSensor?'':S.lux<0?'Waiting for sensor':Math.round(S.lux)+' lx';
 $('speedV').textContent=speedTxt($('speed').value);
 $('amountV').textContent=amtTxt($('amount').value);
 renderChoice(M,'amount',S.amount[m]);renderSub(M,m);if(M.amt2)renderChoice(M,'amount2',S.amount2[m]);
 $('amt3Wrap').style.display=M.amt3&&shown(M,'amt3')?'':'none';
 if(M.amt3){$('amt3L').textContent=M.amt3;if(document.activeElement!==$('amount3'))$('amount3').value=S.amount3[m];
  $('amount3V').textContent=$('amount3').value+'%';renderChoice(M,'amount3',S.amount3[m]);}
 $('textWrap').style.display=M.text?'':'none';
 if(M.text){$('textL').textContent=M.text;if(document.activeElement!==$('msgText'))$('msgText').value=S.msg||''}
 $('amt4Wrap').style.display=M.amt4&&shown(M,'amt4')?'':'none';
 if(M.amt4){$('amt4L').textContent=M.amt4;if(document.activeElement!==$('amount4'))$('amount4').value=S.amount4[m];
  $('amount4V').textContent=$('amount4').value+'%';renderChoice(M,'amount4',S.amount4[m]);}
 $('brightV').textContent=$('brightness').value+'%';
 $('rotation').value=S.rotation;
 const CO=S.colour;
 if(document.activeElement!==$('corder'))$('corder').value=CO.order;
 for(const k of ['r','g','b']){if(document.activeElement!==$('lv'+k))$('lv'+k).value=CO[k];$('lv'+k+'V').textContent=$('lv'+k).value+'%';}
 const W=S.power;
 if(document.activeElement!==$('psu'))$('psu').value=W.psu;
 $('powerNow').textContent=`~${W.amps} A`+(W.limit<98?`, dimmed to ${W.limit}% to protect it`:'');
 const I=S.imu;
 $('autoRow').style.display=I.ok?'':'none';
 $('autoRotate').classList.toggle('on',!!I.auto);
 $('imuNote').textContent=!I.ok?'':(I.auto&&MODES[m].name=='Tilt tank'?'Auto-orient pauses in the tilt tank so the liquid can flow.':'');
 const RN=['Horizontal','Vertical','Horizontal (flipped)','Vertical (flipped)'];
 $('sensed').textContent=!I.ok?'':(I.sensed<0?'lying flat':RN[I.sensed]);
 if(document.activeElement!==$('ioff'))$('ioff').value=I.offset;
 {const H=I.health??(I.ok?3:0);
  $('imuState').textContent=I.chip+': '+['not found','connected, but not sending readings','connected, readings look wrong ('+I.g+' g, expected about 1 g)','connected and working ('+I.g+' g)'][H];
  $('imuState').style.color=H==3?'var(--ok,#5fd38d)':'var(--err,#ff6b6b)';}
 $('wifiState').textContent=S.wifi.sta?'connected, '+S.wifi.ip:'access point mode';
 if(document.activeElement!==$('ssid')&&!$('ssid').dataset.touched)$('ssid').value=S.wifi.ssid;
 if(document.activeElement!==$('wod'))$('wod').value=S.wifi.wod;
 {const Wt=S.weather;if(document.activeElement!==$('wunit'))$('wunit').value=Wt.unit;
  $('wState').textContent=!Wt.set?'No place set yet: search for your town below.':
   (Wt.name+' · '+(Wt.valid?`${Math.round(Wt.temp)}°${Wt.unit?'F':'C'}, updated ${Wt.age<1?'just now':Wt.age+' min ago'}`:(Wt.online?'waiting for the first update (shows when the Weather effect is on)':'the panel is not on your WiFi')));}
 if(!hwDirty){$('driver').value=S.hw.driver;$('clkphase').value=S.hw.clkphase;$('depth').value=S.hw.depth;$('clk').value=S.hw.clk;$('refresh').value=S.hw.refresh;$('blank').value=S.hw.blank;$('panel').value=S.hw.panel;$('chain').value=S.hw.chain;}
 {const PS=[[64,32],[80,40],[64,64],[96,48],[128,32],[128,64]],ps=PS[+$('panel').value]||PS[5],mx=Math.floor(256/ps[0]);
  $('chain').max=mx;$('chain').disabled=mx<2;if(+$('chain').value>mx)$('chain').value=mx;
  const n=+$('chain').value;$('chainV').textContent=n;
  $('sizeNote').textContent=`The picture is ${ps[0]*n} × ${ps[1]} pixels`+(mx>1?` (up to ${mx} of these panels, 256 pixels across)`:'')+'. Chained panels connect output to input, left to right as you look at them.'+(ps[0]*n*ps[1]>8192?' A picture this big leaves less memory for colour: 256 × 64 runs at about 5-bit colour (one 128 × 64 panel gets 12-bit).':'');}
 {const r=S.hw.ram0,px=S.hw.pw?S.hw.pw*S.hw.ph:8192,fit=[12,11,10,9].find(b=>r*1024>2*px*b+2*px+40960);
  $('depthNote').textContent=+$('refresh').value==3?'Maximum refresh rate always uses 8-bit colour, with two buffers when they fit.':r?`${r} KB of RAM is free for the panel. Two buffers fit `+(fit?`up to ${fit}-bit`:'only at 8-bit')+
   `; 12-bit needs about ${Math.round((2*px*12+2*px+40960)/1024)} KB that way. One buffer needs half as much, so 12-bit fits, but the panel can briefly show a frame that is half drawn (hard to see on slow effects). Dithering keeps gradients smooth at any depth.`:'';}
 $('hwPend').hidden=!hwDirty;$('hwSave').classList.toggle('warn',hwDirty);
 const P=S.perf;
 $('status').textContent=(S.hw.bits?`Panel: ${S.hw.bits}-bit, ${S.hw.dbl?'double':'single'} buffer, ${S.hw.hz} Hz refresh. `:'')+
  (P.fps?`Animation: ${P.fps} fps (effect ${P.step}+${P.draw} ms; panel ${P.push} ms on the other core, waited ${P.wait} ms), ${P.ram} KB RAM free.`:'');
 const C=S.clock;
 $('clockOn').classList.toggle('on',!!C.on);
 $('clockOpts').style.display=C.on?'':'none';
 posBtns.forEach((b,i)=>b.classList.toggle('on',POS_GRID[i]==C.pos));$('clockSize').value=C.size;$('clock24').value=C.h24;$('tz').value=C.tz;
 $('clockFont').value=C.font;$('clockStack').value=C.stack;
 $('ampmRow').style.display=C.h24?'none':'';
 $('clockAmPm').classList.toggle('on',!!C.ampm);$('clockDateOn').classList.toggle('on',!!C.date);$('dateStyleWrap').hidden=!C.date;if(C.date)$('clockDate').value=C.date;$('clockBlink').classList.toggle('on',!!C.blink);$('clockBorder').classList.toggle('on',!!C.border);
 if(C.on)clockPick.refresh();
 if(document.activeElement!==$('clockBright'))$('clockBright').value=C.bright;
 $('clockBrightV').textContent=$('clockBright').value+'%';
 $('clockNote').textContent=C.synced?'':'Waiting for the time. It comes from the internet, or from this page when the panel has no internet.';
}
// Favourites: S.fav[m] = 0 not a favourite, else the time it shows when cycling (FAV_TIMES[S.fav[m]])
const FAV_TIMES=['','30 seconds','1 minute','2 minutes','3 minutes','5 minutes','10 minutes','15 minutes','30 minutes','1 hour'],FAV_DEFAULT=5;
function favSelect(sel,v){if(!sel.options.length)FAV_TIMES.forEach((t,i)=>{if(i){const o=document.createElement('option');o.value=i;o.textContent=t;sel.appendChild(o)}});
 if(document.activeElement!==sel)sel.value=v||FAV_DEFAULT}
let favSig='',cycleLeft=-1,cycleAt=0;
function mmss(s){s=Math.max(0,s);return Math.floor(s/60)+':'+String(s%60).padStart(2,'0')}
function cycleText(){if(!S||!S.cycle.on)return'';const M=MODES[S.mode];
 if(cycleLeft<0)return M.name+' is not a favourite: it stays 5 minutes, then the favourites carry on.';
 return 'Next effect in '+mmss(cycleLeft-Math.floor((Date.now()-cycleAt)/1000))+'. Clap control steps through favourites only while this is on.'}
function renderFavs(){
 const m=S.mode,F=S.fav,order=[].concat(...GROUPS.map(g=>g[2])).map(n=>MODES.findIndex(M=>M.name==n)).filter(i=>i>=0);
 MODES.forEach((M,i)=>{if(!order.includes(i))order.push(i)});
 const favs=order.filter(i=>F[i]);
 $('curName').textContent=MODES[m].name;$('viewName').textContent=MODES[m].name;
 $('favBtn').textContent=F[m]?'\u2605 Favourite':'\u2606 Add to favourites';$('favBtn').classList.toggle('on',!!F[m]);
 $('favSel').style.display=F[m]?'':'none';favSelect($('favSel'),F[m]);
 $('favEmpty').style.display=favs.length?'none':'';
 $('cycleOn').classList.toggle('on',!!S.cycle.on);
 $('cycleOpts').style.display=S.cycle.on&&favs.length?'':'none';
 $('shuffle').classList.toggle('on',!!S.cycle.shuffle);
 $('favTimesWrap').style.display=favs.length?'':'none';
 cycleLeft=S.cycle.left;cycleAt=Date.now();$('cycleNote').textContent=cycleText();
 const sig=favs.join(',');
 if(sig!=favSig){favSig=sig;  // rebuild the favourite tabs and the timer list
  $('favTabs').innerHTML='';$('favTimes').innerHTML='';
  favs.forEach(i=>{const b=document.createElement('button');b.className='tab';b.textContent=MODES[i].name;b.dataset.m=i;b.onclick=()=>send({mode:i});$('favTabs').appendChild(b);
   const r=document.createElement('div');r.className='favrow';r.dataset.m=i;
   const n=document.createElement('span');n.textContent=MODES[i].name;
   const sel=document.createElement('select');sel.onchange=()=>send({fav:i,favTime:sel.value});
   const x=document.createElement('button');x.className='btn';x.textContent='\u2715';x.title='Remove from favourites';x.onclick=()=>send({fav:i,favTime:0});
   r.append(n,sel,x);$('favTimes').appendChild(r)})}
 $('favTabs').querySelectorAll('.tab').forEach(b=>b.classList.toggle('on',+b.dataset.m==m));
 $('favTimes').querySelectorAll('.favrow').forEach(r=>favSelect(r.querySelector('select'),F[+r.dataset.m]));
}
$('favBtn').onclick=()=>send({fav:S.mode,favTime:S.fav[S.mode]?0:FAV_DEFAULT});
$('favSel').onchange=()=>send({fav:S.mode,favTime:$('favSel').value});
$('cycleOn').onclick=()=>send({cycle:S.cycle.on?0:1});
$('shuffle').onclick=()=>send({shuffle:S.cycle.shuffle?0:1});
// Setup open and on screen (on a phone it can be open on a section that is not showing)
const setupOpen=()=>[...document.querySelectorAll('details[open]:not(#favTimesWrap)')].some(d=>d.offsetParent);
// while cycling, the panel changes effect by itself: count down here, and check in every 5 s
setInterval(()=>{if(S&&S.cycle.on)$('cycleNote').textContent=cycleText()},1000);
setInterval(()=>{if(S&&(S.cycle.on||S.sub[S.mode]||((S.lightSensor||(S.meterMic&&S.mic.on))&&$('lightSensor').offsetParent))&&!document.hidden&&!setupOpen())fetch('/api/state').then(r=>r.json()).then(s=>{S=s;render()}).catch(()=>{})},5000);

// clock position: a 3 x 3 grid of the panel (firmware numbers: 0 centre, 1 top, 2 bottom, 3 top left,
// 4 top right, 5 left, 6 right, 7 bottom left, 8 bottom right)
const POS_GRID=[3,1,4,5,0,6,7,2,8],POS_NAMES=['Top left','Top','Top right','Left','Centre','Right','Bottom left','Bottom','Bottom right'];
const posBtns=POS_GRID.map((v,i)=>{const b=document.createElement('button');b.title=POS_NAMES[i];b.setAttribute('aria-label',POS_NAMES[i]);
 b.onclick=()=>send({clockPos:v});$('clockPos').appendChild(b);return b});
// effect tabs in groups (GROUPS, from /modes.js: the panel's buttons step through effects in the same order)
const tabBtns=MODES.map((M,i)=>{const b=document.createElement('button');b.className='tab';b.textContent=M.name;b.onclick=()=>send({mode:i});return b});
{const placed=new Set(),G=GROUPS.concat([['Other','',MODES.map(M=>M.name)]]);
 G.forEach(([title,state,names],gi)=>{const t=document.createElement('div');t.className='tabs';
  names.forEach(n=>{const i=MODES.findIndex(M=>M.name==n);if(i>=0&&!placed.has(i)){placed.add(i);t.appendChild(tabBtns[i])}});
  if(!t.children.length)return;  // 'Other' only shows if an effect was left out of GROUPS
  const h=document.createElement('div');h.className='note';h.style.margin=gi?'14px 0 8px':'0 0 8px';h.textContent=title+' ';
  if(state){const sp=document.createElement('span');sp.id=state;h.appendChild(sp)}
  $('groups').append(h,t)})}
$('power').onclick=()=>send({on:S.on?0:1});
for(const k of ['speed','amount','amount2','amount3','amount4','brightness'])$(k).oninput=e=>{
 const v=e.target.value;
 $(k=='brightness'?'brightV':k+'V').textContent=k=='speed'?speedTxt(v):k=='amount'?amtTxt(v):k=='amount2'?amt2Txt(v):v+'%';
 later(k,{[k]:v})};
$('rotation').onchange=e=>send({rotation:e.target.value});
// colour editor (custom colours, clock colours): pick a swatch, adjust hue / saturation /
// brightness; the sliders start at the swatch's colour and the panel follows live
function hsv2rgb(h,s,v){s/=100;v/=100;const f=n=>{const k=(n+h/60)%6;return Math.round(255*(v-v*s*Math.max(0,Math.min(k,4-k,1))))};return[f(5),f(3),f(1)]}
function rgb2hsv(r,g,b){r/=255;g/=255;b/=255;const mx=Math.max(r,g,b),mn=Math.min(r,g,b),d=mx-mn;let h=0;
 if(d){h=mx==r?((g-b)/d)%6:mx==g?(b-r)/d+2:(r-g)/d+4;h*=60;if(h<0)h+=360}return[Math.round(h),Math.round(mx?d/mx*100:0),Math.round(mx*100)]}
const hex=c=>'#'+c.map(x=>x.toString(16).padStart(2,'0')).join('');
function makePicker(o){
 const P={sel:0,drag:false,hue:0,t:0},H=$(o.h),Sa=$(o.s),V=$(o.v);
 const paint=()=>{const h=+H.value,s=+Sa.value,v=+V.value;
  H.style.background='linear-gradient(90deg,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#f00)';
  Sa.style.background=`linear-gradient(90deg,${hex(hsv2rgb(h,0,v))},${hex(hsv2rgb(h,100,v))})`;
  V.style.background=`linear-gradient(90deg,#000,${hex(hsv2rgb(h,s,100))})`;
  $(o.h+'V').textContent=h+'°';$(o.s+'V').textContent=s+'%';$(o.v+'V').textContent=v+'%';};
 const load=hx=>{const n=parseInt(hx.slice(1),16),[h,s,v]=rgb2hsv(n>>16,(n>>8)&255,n&255);
  H.value=s?h:P.hue;if(s)P.hue=h;Sa.value=s;V.value=v;paint();};
 P.refresh=()=>{o.sw.forEach((id,k)=>{const b=$(id);b.classList.toggle('sel',k==P.sel);if(!(k==P.sel&&P.drag))b.style.background=o.get(k)});
  if(!P.drag)load(o.get(P.sel));};
 o.sw.forEach((id,k)=>$(id).onclick=()=>{P.sel=k;P.drag=false;P.refresh()});
 [H,Sa,V].forEach(el=>el.oninput=()=>{P.drag=true;clearTimeout(P.t);P.t=setTimeout(()=>P.drag=false,1500);P.hue=+H.value;paint();
  const hx=hex(hsv2rgb(+H.value,+Sa.value,+V.value));$(o.sw[P.sel]).style.background=hx;o.set(P.sel,hx)});
 return P;}
custPick=makePicker({sw:['cs0','cs1','cs2','cs3'],h:'hue',s:'sat',v:'val',get:k=>'#'+S.custom[S.mode].substr(k*6,6),
 set:(k,h)=>{const m=S.mode;S.custom[m]=S.custom[m].substr(0,k*6)+h.slice(1)+S.custom[m].substr(k*6+6);later('cc'+k,{['c'+k]:h.slice(1)})}});
clockPick=makePicker({sw:['ks0','ks1'],h:'khue',s:'ksat',v:'kval',get:k=>'#'+(k?S.clock.edge:S.clock.col),
 set:(k,h)=>{if(k)S.clock.edge=h.slice(1);else S.clock.col=h.slice(1);later('ck'+k,{[k?'clockEdge':'clockCol']:h.slice(1)})}});
$('gbody').onchange=e=>send({gbody:e.target.value});
$('gcyc').onchange=e=>send({gcyc:e.target.value});
$('gfor').onchange=()=>render();
$('glight').onchange=e=>send({gfor:gEdit(),glight:e.target.value});
$('gsuncol').onchange=e=>send({gfor:6,glight:e.target.value});
$('gbhcol').onchange=e=>send({gfor:7,glight:e.target.value});
$('gcity').onclick=()=>send({gcity:S.globe.city?0:1});
for(const [id,key] of [['ga','ga'],['gb','gb'],['grot','grot']])$(id).oninput=e=>{const v=e.target.value,k=gEdit();
 S.globe[key.slice(1)][k]=+v;renderGlobe();later(id,{gfor:k,[key]:v})};
$('gmoon').onchange=e=>{S.globe.a[1]=+e.target.value;renderGlobe();send({gfor:1,ga:e.target.value})};
$('gflag').onclick=()=>{const k=gEdit();send({gfor:k,gflag:S.globe.flag[k]?0:1})};
$('gstars').onclick=()=>send({gstars:S.globe.stars?0:1});
$('tog2').onclick=()=>send({flag:S.flag[S.mode]?0:1});
$('tog3').onclick=()=>send({flag2:S.flag2[S.mode]?0:1});
$('tog4').onclick=()=>send({flag3:S.flag3&&S.flag3[S.mode]?0:1});
$('react').onclick=()=>send({react:S.react[S.mode]?0:1});
$('restartBtn').onclick=()=>send({restart:1});
$('clap').onchange=e=>send({clap:e.target.value});
['Nothing','Next effect','Previous effect','Next favourite','Previous favourite','Cycle favourites on or off','Shuffle on or off',
 'Random effect','Random favourite','Next colours','Previous colours','Turn the picture','Auto-orient on or off','Pause or carry on',
 'Start the effect again','Clock on or off','Show the time and date','Microphone on or off','Panel on or off'].forEach((t,i)=>{
 for(const id of['btn3','btn3h']){const o=document.createElement('option');o.value=i;o.textContent=t;$(id).appendChild(o)}});
$('btn3').onchange=e=>send({btn3:e.target.value});
$('btn3h').onchange=e=>send({btn3h:e.target.value});
$('tog').onclick=()=>send({amount2:S.amount2[S.mode]>=50?0:100});
const pinIds=['wifiPin','brightPin','actionPin'];
for(const id of pinIds){
 for(const [pin,label] of [[-1,'Disconnected'],[6,'Up'],[7,'Down'],[12,'A0'],[3,'A1'],[9,'A2'],[10,'A3'],[11,'A4'],[8,'RX'],[18,'TX']])
   $(id).add(new Option(pin<0?label:label+' (GPIO '+pin+')',pin));
}
$('applyPins').onclick=async()=>{
 const q=new URLSearchParams(pinIds.map(id=>[id,$(id).value]));
 try{const r=await fetch('/api/set?'+q);if(!r.ok)throw Error(await r.text());
 S=await r.json();render();$('pinResult').textContent='Button pins saved.'}
 catch(e){$('pinResult').textContent=e.message}
};
$('meterMic').onchange=e=>send({meterMic:e.target.value});
$('lightSensor').onchange=e=>send({lightSensor:e.target.value});
$('psu').onchange=e=>send({psu:e.target.value});
$('webOutput').onchange=e=>send({webOutput:e.target.value});
$('wod').onchange=e=>send({wod:e.target.value});
$('otaGo').onclick=()=>{const f=$('otaFile').files[0];if(!f){$('otaMsg').textContent='Choose the Ambi .bin file first.';return}
 const fd=new FormData();fd.append('firmware',f,f.name);const x=new XMLHttpRequest();
 x.open('POST','/update?key='+encodeURIComponent($('otaKey').value));
 $('otaProg').hidden=false;$('otaGo').disabled=true;$('otaMsg').textContent='Uploading...';
 x.upload.onprogress=e=>{if(e.lengthComputable)$('otaProg').value=e.loaded/e.total*100};
 x.onload=()=>{$('otaMsg').textContent=x.responseText;$('otaGo').disabled=false;if(x.status==200)setTimeout(()=>location.reload(),9000)};
 x.onerror=()=>{$('otaMsg').textContent='Upload failed: lost the connection to the panel.';$('otaGo').disabled=false};
 x.send(fd)};
$('pwSave').onclick=()=>fetch('/api/otapw',{method:'POST',body:new URLSearchParams({old:$('pwOld').value,pw:$('pwNew').value})})
 .then(r=>r.text()).then(t=>{$('pwMsg').textContent=t;$('pwOld').value=$('pwNew').value='';
  fetch('/api/state').then(r=>r.json()).then(s=>{S=s;render()})});
$('wunit').onchange=e=>send({wunit:e.target.value});
$('wSearch').onclick=()=>{const q=$('wQuery').value.trim();if(!q)return;$('wResults').textContent='Searching...';
 fetch('https://geocoding-api.open-meteo.com/v1/search?count=6&name='+encodeURIComponent(q)).then(r=>r.json()).then(j=>{
  const R=$('wResults');R.innerHTML='';if(!j.results||!j.results.length){R.textContent='No places found.';return}
  j.results.forEach(r=>{const b=document.createElement('button');b.className='btn';b.style.marginTop='0';
   const nm=[r.name,r.admin1,r.country_code].filter(Boolean).join(', ');b.textContent=nm;
   b.onclick=()=>{send({wlat:r.latitude.toFixed(4),wlon:r.longitude.toFixed(4),wname:nm});R.innerHTML='';$('wQuery').value=''};R.appendChild(b)})})
 .catch(()=>$('wResults').textContent='Search needs internet on this phone or computer.')};
$('corder').onchange=e=>send({corder:e.target.value});
for(const k of ['lvr','lvg','lvb'])$(k).oninput=e=>{$(k+'V').textContent=e.target.value+'%';later(k,{[k]:e.target.value})};
$('mic').onclick=()=>send({mic:S.mic&&S.mic.on?0:1});
$('micWarnB').onclick=()=>send({mic:1});
$('autoRotate').onclick=()=>send({autoRotate:S.imu.auto?0:1});
$('ioff').onchange=e=>fetch('/api/imu?offset='+e.target.value).then(r=>r.json()).then(s=>{S=s;render()});
setInterval(()=>{if(setupOpen())fetch('/api/state').then(r=>r.json()).then(s=>{S=s;render()}).catch(()=>{})},1000);
$('ssid').oninput=()=>$('ssid').dataset.touched=1;
// WiFi scan: start, poll until done, list strongest first
function bars(r){return r>-55?'▂▄▆█':r>-67?'▂▄▆ ':r>-78?'▂▄  ':'▂   '}
$('scanBtn').onclick=()=>{const L=$('scanList');L.textContent='Looking for networks...';$('scanBtn').disabled=true;
 const poll=first=>fetch('/api/scan'+(first?'?start=1':'')).then(r=>r.json()).then(j=>{
  if(j.running){setTimeout(()=>poll(false),1000);return}
  $('scanBtn').disabled=false;L.innerHTML='';
  if(!j.nets.length){L.textContent='No networks found. Try again, or type the name below.';return}
  j.nets.sort((a,b)=>b.rssi-a.rssi).forEach(n=>{const b=document.createElement('button');b.className='btn';b.style.marginTop='0';
   b.style.display='flex';b.style.justifyContent='space-between';b.style.gap='10px';
   const nm=document.createElement('span');nm.textContent=n.ssid;const sig=document.createElement('span');
   sig.textContent=(n.lock?'🔒 ':'')+bars(n.rssi);sig.style.fontFamily='monospace';sig.style.color='var(--dim)';
   b.append(nm,sig);b.onclick=()=>{$('ssid').value=n.ssid;$('ssid').dataset.touched=1;L.innerHTML='';
    if(n.lock){$('pass').value='';$('pass').focus()}else $('pass').value=''};L.appendChild(b)})})
 .catch(()=>{$('scanBtn').disabled=false;L.textContent='Scan failed. Try again.'});
 poll(true)};
$('wifiSave').onclick=()=>{fetch('/api/wifi',{method:'POST',body:new URLSearchParams({ssid:$('ssid').value,pass:$('pass').value})});
 $('wifiState').textContent='restarting...'};
document.querySelectorAll('.hwsel').forEach(el=>el.onchange=()=>{hwDirty=true;render()});
$('hwSave').onclick=()=>{fetch('/api/hw?'+new URLSearchParams({driver:$('driver').value,clkphase:$('clkphase').value,depth:$('depth').value,clk:$('clk').value,refresh:$('refresh').value,blank:$('blank').value,panel:$('panel').value,chain:$('chain').value}));
 $('hwSave').textContent='Restarting...';$('hwSave').disabled=true;
 setTimeout(()=>location.reload(),6000)};
TIMEZONES.forEach((t,i)=>{const o=document.createElement('option');o.value=i;o.textContent=t;$('tz').appendChild(o)});
$('clockOn').onclick=()=>send({clockOn:S.clock.on?0:1});
for(const k of ['clockSize','clock24','tz','clockFont','clockStack'])$(k).onchange=e=>send({[k]:e.target.value});
$('clockDateOn').onclick=()=>send({clockDate:S.clock.date?0:(+localStorage.getItem('dateStyle')||1)});
$('clockDate').onchange=e=>{localStorage.setItem('dateStyle',e.target.value);send({clockDate:e.target.value})};
for(const k of ['clockAmPm','clockBlink','clockBorder'])$(k).onclick=()=>{const key=k.slice(5).toLowerCase();send({[k]:S.clock[key]?0:1})};
$('clockBright').oninput=e=>{$('clockBrightV').textContent=e.target.value+'%';later('clockBright',{clockBright:e.target.value})};
// share the phone's time so the clock works even without internet (access point mode)
send({epoch:Math.floor(Date.now()/1000)});

// ---- Live view: the panel's current frame (/api/frame, RGB565) drawn as round LEDs
(()=>{
  const cv=$('view'),ctx=cv.getContext('2d'),src=document.createElement('canvas'),sctx=src.getContext('2d');
  let on=localStorage.getItem('live')!=null?localStorage.getItem('live')==='1':innerWidth>=900;  // default: on for wide screens
  let lastNote='';
  const note=t=>{if(t!==lastNote){lastNote=t;$('viewNote').textContent=t}};  // only when it changes: no flicker
  let running=false,mask=null,img=null;
  const K=6;  // canvas pixels per LED
  function dots(){  // black with a round hole for each LED
    const m=document.createElement('canvas');m.width=m.height=K;const c=m.getContext('2d');
    c.fillStyle='#050505';c.fillRect(0,0,K,K);c.globalCompositeOperation='destination-out';
    c.beginPath();c.arc(K/2,K/2,K*0.42,0,7);c.fill();return ctx.createPattern(m,'repeat');
  }
  function draw(buf){
    const d=new DataView(buf),w=d.getUint16(0,true),h=d.getUint16(2,true);
    if(!w||!h||buf.byteLength<4+2*w*h)return;
    if(src.width!==w||src.height!==h){src.width=w;src.height=h;img=sctx.createImageData(w,h);cv.width=w*K;cv.height=h*K;mask=null}
    const px=img.data;
    for(let i=0;i<w*h;i++){const v=d.getUint16(4+2*i,true),r=v>>11,g=(v>>5)&63,b=v&31;
      px[4*i]=r<<3|r>>2;px[4*i+1]=g<<2|g>>4;px[4*i+2]=b<<3|b>>2;px[4*i+3]=255}
    sctx.putImageData(img,0,0);
    if(!mask)mask=dots();
    ctx.globalCompositeOperation='source-over';ctx.globalAlpha=1;ctx.imageSmoothingEnabled=false;
    ctx.drawImage(src,0,0,w*K,h*K);
    ctx.fillStyle=mask;ctx.fillRect(0,0,w*K,h*K);
    ctx.globalCompositeOperation='lighter';ctx.globalAlpha=0.22;ctx.imageSmoothingEnabled=true;  // a soft glow round the LEDs
    ctx.drawImage(src,0,0,w*K,h*K);
    ctx.globalCompositeOperation='source-over';ctx.globalAlpha=1;
  }
  async function loop(){
    if(running)return;running=true;
    while(on&&!document.hidden){
      const t=performance.now();
      try{
        const r=await fetch('/api/frame',{cache:'no-store'});
        if(r.status===200){draw(await r.arrayBuffer());note('')}
        else{note(S&&!S.on?'The panel is off.':'Waiting for a frame...')}
      }catch(e){note('Not connected.')}
      await new Promise(res=>setTimeout(res,Math.max(30,110-(performance.now()-t))));  // up to about 9 a second
    }
    running=false;
  }
  function show(){$('liveOn').classList.toggle('on',on);$('viewWrap').hidden=!on;if(on)loop()}
  $('liveOn').onclick=()=>{on=!on;localStorage.setItem('live',on?'1':'0');show()};
  document.addEventListener('visibilitychange',()=>{if(!document.hidden)show()});
  show();
})();
// ---- Phones: the bar at the bottom shows one section at a time (each keeps its own scroll position)
(()=>{const T=['fx','adj','clock','panel'],pos={},main=document.querySelector('main');
  let cur=localStorage.getItem('tab');if(!T.includes(cur))cur='fx';
  const set=t=>{cur=t;main.dataset.tab=t;localStorage.setItem('tab',t);
    document.querySelectorAll('#tabbar button').forEach(b=>b.classList.toggle('on',b.dataset.t==t))};
  const go=t=>{if(t==cur){scrollTo(0,0);return}pos[cur]=scrollY;set(t);scrollTo(0,pos[t]||0)};
  document.querySelectorAll('#tabbar button').forEach(b=>b.onclick=()=>go(b.dataset.t));
  $('viewName').onclick=()=>go('adj');
  set(cur);
})();
// ---- Wide screens: pin each column so its bottom stops at the bottom of the window. With two columns,
// the right one is the effect card with the panel cards under it, so those two move as one.
(()=>{const A=$('colA'),B=$('colB'),C=$('colC');
  const fit=()=>{if(innerWidth<900)return;const vh=innerHeight-parseFloat(getComputedStyle(document.querySelector('main')).paddingBottom),three=innerWidth>=1400,
    hA=A.offsetHeight,hB=B.offsetHeight,hC=C.offsetHeight,top=h=>Math.min(0,vh-h);
    A.style.setProperty('--st',top(hA)+'px');
    if(three){B.style.setProperty('--st',top(hB)+'px');C.style.setProperty('--st',top(hC)+'px')}
    else{const t=top(hB+hC);B.style.setProperty('--st',t+'px');C.style.setProperty('--st',(t+hB)+'px')}};
  const ro=new ResizeObserver(fit);[A,B,C].forEach(c=>ro.observe(c));addEventListener('resize',fit);fit();
})();
// ---- Look: gradient fill on the sliders up to their value
const fillRange=el=>{const lo=+el.min||0,hi=el.max===''?100:+el.max,v=+el.value;el.style.setProperty('--p',(hi>lo?(v-lo)/(hi-lo)*100:0)+'%')};
const fillAll=()=>document.querySelectorAll('input[type=range]').forEach(fillRange);
document.addEventListener('input',e=>{if(e.target.type==='range')fillRange(e.target)},true);
{const _render=render;render=function(){const r=_render.apply(this,arguments);fillAll();return r}}
fillAll();
</script></body></html>)HTML";
