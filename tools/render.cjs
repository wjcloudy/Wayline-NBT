// Optional regeneration of the fixed visual layers. The native application uses
// the checked-in PNGs and draws all changing data, charts and controls in C++.
const fs=require('fs')
const {chromium}=require(process.env.PW || 'playwright')
function draw(art) {
const white='#f8fcff',ice='#69d6ff'
const rect=(x,y,w,h,c,r=0,o=1)=>`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${r}" fill="${c}" opacity="${o}"/>`
const path=(d,c,stroke='none',sw=0,o=1)=>`<path d="${d}" fill="${c}" stroke="${stroke}" stroke-width="${sw}" opacity="${o}"/>`
const lin=(id,stops,x=1,y=0)=>`<linearGradient id="${id}" x2="${x}" y2="${y}">${stops.map(([n,c,v=1])=>`<stop offset="${n}" stop-color="${c}" stop-opacity="${v}"/>`).join('')}</linearGradient>`
const url=id=>'url(#'+id+')'
const grad=(x,y,w,h,c,o=1)=>`<ellipse cx="${x}" cy="${y}" rx="${w}" ry="${h}" fill="url(#${c})" opacity="${o}"/>`
const colors={sky:'#258cff',deep:'#003774',lit:'#bcefff',black:'#01050d',water:'#096fdf'}
const glyphs={
 sun:'M16 1v5m0 20v5M1 16h5m20 0h5M5.5 5.5l3.6 3.6m13.8 13.8 3.6 3.6M5.5 26.5l3.6-3.6M23 9l3.5-3.5M23 16a7 7 0 1 0-14 0a7 7 0 1 0 14 0',
 ev:'M2 8h25v16H2zM30 13v6M17 11l-5 6h6l-4 5',
 car:'M2 24v-8l4-4 3-6h14l3 6 4 4v8H2Zm4-12h20M6 17l5 1m10 0 5-1M5 24v3m22-3v3',
 nav:'M3 29L16 2l13 27-13-7z',
 pin:'M16 30C11 24 5 18 5 12a11 11 0 0 1 22 0c0 6-6 12-11 18zM20 12a4 4 0 1 0-8 0 4 4 0 1 0 8 0',
 distance:'M6 26h14c7 0 7-10 0-10h-8C5 16 5 6 12 6h12M2 26a3 3 0 1 0 6 0 3 3 0 1 0-6 0M24 6a3 3 0 1 0 6 0 3 3 0 1 0-6 0',
 time:'M29 16a13 13 0 1 0-26 0 13 13 0 1 0 26 0M16 7v10l6 3',
 thermometer:'M12 19V6a4 4 0 0 1 8 0v13a7 7 0 1 1-8 0ZM16 15v10M24 7h4M24 12h3'
}
function icon(i,x,y,sz=28,c=white,sw=2){return `<g transform="translate(${x} ${y}) scale(${sz/32})" stroke-linecap="round" stroke-linejoin="round">${path(glyphs[i],'none',c,sw)}</g>`}
function mark(x,y,c,accent,scale=1){return `<g transform="translate(${x} ${y}) scale(${scale})">${path('M0 0h8l7 20L24 0h7l6 20L46 0h8L40 31h-7L27 12l-9 19h-7Z',c)}${path('M46 0h8L40 31h-7Z',accent)}</g>`}
function defs(){
return '<defs>'+Object.entries(colors).map(([id,c])=>`<radialGradient id="${id}"><stop stop-color="${c}"/><stop offset="1" stop-color="${c}" stop-opacity="0"/></radialGradient>`).join('')+
lin('blue',[[0,'#081527'],[.46,'#08193c'],[1,'#010513']],.95,.25)+
lin('skyline',[[0,ice,0],[.27,'#c1f7ff'],[.54,'#3599ff'],[1,'#1064a3',0]])+
lin('meter',[[0,'#156dff'],[.57,'#52caff'],[1,'#8fe6ff']])+
lin('header',[[0,'#020b16',.96],[.56,'#020d1d',.89],[1,'#061627',0]],0,1)+
lin('edge',[[0,'#020c19',0],[.58,'#051323',0],[.89,'#010912',.88],[1,'#010810']])+
lin('tab',[[0,'#50bbff',.09],[1,'#339dff',.24]],0,1)+
lin('floor',[[0,'#1262b0',.6],[.48,'#092e58',.55],[1,'#040f21',.23]],0,1)+
'<pattern id="mesh" width="5" height="5" patternUnits="userSpaceOnUse"><circle cx="1" cy="1" r=".65" fill="#87cfff" opacity=".22"/></pattern>'+
lin('fadeR',[[0,'#020b18',0],[.549,'#031225',0],[.635,'#030d1d',.995],[1,'#030916']])+
lin('quick',[[0,'#194972',.98],[.24,'#0d2842',.95],[.98,'#041222',.96]],.33,.97)+
lin('trace',[[0,'#2ab8ff',.68],[1,'#005dce',.015]],0,1)+
'</defs>'}
function car(x,base,w){
 const h=w*793/1983, y=base-h
 let shadow=grad(x+.52*w,base-.022*w,.578*w,.071*w,'black',.67)
 shadow+=grad(x+.52*w,base-.012*w,.51*w,.039*w,'black',.99)
 shadow+=grad(x+.51*w,base-.008*w,.442*w,.024*w,'black',1)
 for(const at of [350/1983,1642/1983]){
   shadow+=grad(x+w*at,base-.004*w,.128*w,.021*w,'black',.99)
   shadow+=grad(x+w*at,base,.092*w,.01*w,'black',1)
 }
 return shadow+'<use href="#bodywork" transform="translate('+x+' '+y+') scale('+(w/1983)+')"/>'
}

Object.assign(glyphs,{tiles:'M3 4h11v24H3zM18 4h11v10H18zM18 18h11v10H18z',plug:'M10 2v9M22 2v9M6 11h20v4a10 10 0 0 1-20 0zM16 25v6',tune:'M3 8h7m7 0h12M3 23h14m7 0h5M17 8a3.5 3.5 0 1 1-7 0 3.5 3.5 0 1 1 7 0M24 23a3.5 3.5 0 1 1-7 0 3.5 3.5 0 1 1 7 0',graph:'M3 27h26M4 19l7-9 6 6L28 4',bolt:'M17 2 6 18h9l-1 12 12-17h-9z',flag:'M7 29V4h19l-4 7 4 7H7'})

function basemap(){
 const map=document.createElement('canvas')
 map.width=1440;map.height=540
 const c=map.getContext('2d')
 const x0=(180-1.25762)/360*512,y0=(1-Math.asinh(Math.tan(51.75198*Math.PI/180))/Math.PI)*256
 const scale=458, origin=86
 let xy=(x,y)=>[origin+(x-x0)*scale,164+(y-y0)*scale]
 const cols=['#182e43','#0c2c38','#113553','#18609a','#223e56','#294b68','#456889']
 c.fillStyle='#0b1e34';c.fillRect(0,0,1440,540)
 c.lineJoin='round';c.lineCap='round'
 for(let i=0;i<7;i++){

  c.strokeStyle=c.fillStyle=cols[i];c.lineWidth=[0,0,0,1.3,1.1,1.6,3][i]
  for(const [k,layers] of Object.entries(offline)){
   const [,tx,ty]=k.split('/').map(Number)
   for(let points of layers[i]||[]){
    c.beginPath()
    for(let j=0;j<points.length;j+=2)c.lineTo(...xy(tx+points[j]/4096,ty+points[j+1]/4096))
    i<3?c.fill():c.stroke()
   }
  }
 }
 const track=sample.map(([lon,lat])=>xy((180+lon)/360*512,(1-Math.asinh(Math.tan(lat*Math.PI/180))/Math.PI)*256))
 c.beginPath();track.forEach(p=>c.lineTo(...p))
 for(let [color,w] of [['#003f7b50',28],['#011124',16],['#79deff',11],['#0087ff',7]]){
  c.lineWidth=w;c.strokeStyle=color;c.stroke()
 }
 const [a,b]=track[0],[z]=track.at(-1)
 for(let [x,y,t,size] of [[z+19,134,'Oxford',26],[a-46,b-47,'London',26],[origin+268,231,'High Wycombe',18],[origin+153,427,'Reading',20],[origin+386,382,'Slough',18],[origin+562,223,'Watford',17],[origin+166,128,'Thame',17],[origin+359,122,'Aylesbury',17],[origin+308,462,'Bracknell',17],[origin+37,297,'Wallingford',16]]){

  c.font=(size>20?'600 ':'400 ')+size+'px Segoe UI, sans-serif'
  c.fillStyle=size>20?white:'#b9d2e5';c.strokeStyle='#0b1d2f';c.lineWidth=4
  c.strokeText(t,x,y);c.fillText(t,x,y)
 }
 return map
}

const el=document.querySelector('svg')
el.setAttribute('viewBox','0 0 1440 540')
const body=defs().replace('</defs>','<image id="bodywork" href="'+art+'" width="1983" height="793"/></defs>')
const fade=rect(0,0,1440,540,url('fadeR'))+rect(0,0,1440,112,url('header'))+mark(42,25,white,ice,.84)
const studio=rect(0,0,1440,540,url('blue'))+grad(409,299,590,257,'sky',.7)+grad(421,350,580,83,'lit',.58)+rect(0,355,850,2,url('skyline'))+grad(407,421,463,71,'sky',.27)+car(46,423,743)
const plain=rect(0,0,1440,540,url('blue'))+grad(363,262,690,389,'deep',.58)+rect(0,0,1440,540,url('mesh'),0,.32)
const icons=['car','tiles','nav','ev','plug','distance','tune','time','pin','thermometer','flag','graph','bolt','sun']
const road=basemap()
window.scene=(name)=>{
  document.querySelector('canvas')?.remove()
  if(name==='road')document.body.prepend(road)
  el.innerHTML=body+(name==='symbols'?icons.map((g,i)=>icon(g,i*36+2,2,32,'white')).join(''):
      (name==='studio'?studio:name==='base'?plain:rect(0,489,270,51,'#061321',0,.65))+fade)
}
}
;(async()=>{
 const browser=await chromium.launch({channel:process.env.BROWSER_CHANNEL||'msedge',headless:true})
 try{
   const p=await browser.newPage({viewport:{width:1440,height:540}})
   await p.setContent('<style>body{margin:0}svg,canvas{position:absolute;inset:0}</style><svg width="1440" height="540"></svg>')
   await p.addScriptTag({content:fs.readFileSync('assets/example.js','utf8')})
   await p.evaluate(draw,'data:image/png;base64,'+fs.readFileSync('assets/i3.png').toString('base64'))
   for(const [n,w,h] of [['base',1440,540],['studio',920,540],['road',920,540],['symbols',504,36]]){
      await p.evaluate(name=>window.scene(name),n)
      await p.waitForTimeout(260)
      await p.screenshot({path:'assets/'+n+'.png',clip:{x:0,y:0,width:w,height:h},omitBackground:n==='symbols'})
   }
 }finally{await browser.close()}
})()
