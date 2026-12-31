// A local, self-contained comparison of native screenshots. No generated artwork.
const fs = require('fs')
const path = require('path')
const {pathToFileURL} = require('url')
const {chromium} = require(process.env.PW || 'playwright')
const output = process.env.WAYLINE_OUTPUT || 'output/wayline-drive'
const shots = process.env.WAYLINE_PREVIEWS || 'build/cockpit/captures'
fs.mkdirSync(output,{recursive:true})
const layouts = [
 ['K','Panorama','A high central speed dial with G-force and all four tyres. L is the same layout with the map open.'],
 ['M','Orbit','A moving G-force dot, two power scales and motor output beside the tyre readings. The map keeps all four wheels.'],
 ['N','Vector','A pair of swept tracks separates recovery and power. Watch the live G-force dot with the map open.'],
 ['O','Pulse','Follow motor speed, torque and accelerator position. The map keeps the motor readings.'],
 ['P','Thermal','Compare the pack, motor, inverter and converter with four tyre temperatures.'],
 ['A','Road','Round power gauge, four wheel readings and a running trip summary.'],
 ['B','G-force','Lateral and longitudinal acceleration with a combined reading when both axes are available.'],
 ['C','Power trace','A wider graph for reading the last 30, 60 or 120 seconds.'],
 ['D','Efficiency','Compare energy drawn with recovered energy and trip distance.'],
 ['E','Tyres','Compare each wheel, with battery temperature, efficiency and both peaks on the right.'],
 ['F','Battery','Monitor pack voltage, current, cell temperatures and battery health.'],
 ['G','Night','A quiet outline with larger numbers, power history and range.'],
 ['H','Next turn','Manoeuvre, distance and estimated arrival alongside speed and energy use.'],
 ['I','Chassis','G-force and wheel readings on a single instrument page.'],
 ['J','Twin dials','One dial for road speed and another for battery power.'],
 ['Q','Energy flow','The battery cutaway shows energy direction. The right panel keeps the range visible.']
]
const modes=['wide','split']
const states=['','-map']
const files={},refs={}
function capture(size,id,variant){
  const url=path.join(shots,'drive-'+size+'-'+id+variant+'.png')
  const png=fs.readFileSync(url)
  if(png.readUInt32BE(16)!==(size==='wide'?1440:960)||png.readUInt32BE(20)!==540)throw Error(url)
  const key=require('crypto').createHash('sha256').update(png).digest('hex').slice(0,24)
  files[key]='data:image/png;base64,'+png.toString('base64')
  refs[size+id+variant]=key
}
for(const s of modes)for(const [id] of layouts)for(const v of states)capture(s,id,v)
const palette=`
*{box-sizing:border-box}html{color-scheme:dark;--muted:#94b2c9;--white:#f6faff;--ice:#6ddcfd;--line:#244059;font-family:"Segoe UI",Arial,sans-serif;color:var(--white);background:#060e1b}
body,h1,h2,h3,p,figure{margin:0}body{letter-spacing:.005em}button{font:inherit;cursor:pointer;background:none;color:var(--muted);border:none}
h1,h2{font-weight:550;letter-spacing:-.025em}small,.kicker{font-size:12px;color:var(--ice);text-transform:uppercase;font-weight:650;letter-spacing:.17em}
small{color:var(--muted)}img{display:block;width:100%;height:auto;border-radius:6px}
button:focus-visible{outline:2px solid #fff;outline-offset:2px}
button:hover{color:white;background:#18314a}button[aria-pressed=true]{color:#fff;box-shadow:inset 0 1px #75cfff9c,inset 0 0 0 1px #479ad86b;background:linear-gradient(170deg,#204867,#102e4c 70%)}
b,em{color:var(--ice);font-weight:600;font-style:normal}
`
const layoutCSS=`
body{max-width:1960px;margin:auto;padding:clamp(16px,3vw,52px)}
header,.group,.switches,footer,.head,.tools,.arrows{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
header{padding-bottom:21px;border-bottom:1px solid var(--line)}
header h1{font-size:clamp(26px,2.2vw,42px);margin-top:5px}
.group{border:1px solid #24425d;border-radius:11px;background:#091829;padding:3px;gap:3px}
.group button,.arrows button,.pill{padding:10px 15px;border-radius:8px;font-size:15px;font-weight:550}
.arrows button,.pill{border:1px solid var(--line);background:#0c1c2e}.arrows{gap:8px;flex-wrap:nowrap}
main{display:grid;grid-template-columns:185px 1fr;margin-top:26px;gap:clamp(18px,2.5vw,48px)}
nav{display:flex;flex-direction:column;gap:3px}nav button{text-align:left;display:flex;gap:16px;width:100%;padding:8px 14px;border-radius:7px;white-space:nowrap}
nav button b{width:17px;text-align:center}nav small{margin:3px 0 10px 14px}nav small:nth-of-type(2){margin-top:18px}
nav i{font-style:normal;margin-left:auto;color:var(--ice)}
main h2{font-size:clamp(24px,2vw,32px)}
main section{min-width:0}
p{color:#b2cada;font-size:16px;line-height:1.5}#desc{max-width:890px;margin:8px 0 24px}
#photos{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:18px;margin-bottom:22px}
#photos.single{grid-template-columns:1fr}
#photos.single figure{width:100%;max-width:1440px}#photos.single.split figure{max-width:960px}
figure button{padding:0;width:100%;border-radius:7px;box-shadow:0 0 0 1px #295073;cursor:zoom-in;display:block;overflow:hidden}
figure figcaption{display:flex;align-items:baseline;justify-content:space-between;gap:8px;margin:0 0 12px;font-size:17px;font-weight:500}
figure figcaption small{font-weight:400;font-size:13px;text-transform:none;letter-spacing:normal}
aside{border:1px solid #1e405f;border-radius:13px;background:linear-gradient(120deg,#0b2034,#0a182c);padding:18px 22px;display:grid;grid-template-columns:1fr 1fr;gap:12px 30px}
aside b{font-weight:550}aside div{line-height:1.6;color:#cbdeeb}aside b{display:inline-block;min-width:68px}
footer{padding:20px 0;margin-top:20px;border-top:1px solid var(--line)}footer p{font-size:14px;color:var(--muted)}
dialog{position:fixed;max-width:99vw;background:#020910;border:1px solid #4782a6;border-radius:12px;color:white}
dialog::backdrop{background:#01050ceb}dialog img{max-height:85vh;object-fit:contain}dialog figcaption{margin:0 0 13px}
.tools{gap:8px}.note{font-size:14px;color:var(--muted);max-width:890px;margin:20px 0}
@media(max-width:1330px){#photos{grid-template-columns:1fr;max-width:1040px}main{grid-template-columns:168px 1fr}}
@media(max-width:900px){main{display:block}nav{flex-direction:row;overflow:auto;gap:0;border-bottom:1px solid var(--line);padding-bottom:13px;margin-bottom:18px}nav button{gap:6px;width:auto}nav small{display:none}aside{grid-template-columns:1fr}.group button{font-size:14px;padding:9px}.tools{margin-left:auto}#desc{font-size:15px}header{gap:18px}}
`
const viewer=`<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1">
<title>Drive · 16 layouts for the i3</title><style>${palette}${layoutCSS}</style>
<header><div><div class=kicker>BMW i3 &nbsp; / &nbsp; Native NBT</div><h1>Drive layouts</h1></div>
<div class=switches>
<div class=group role=group aria-label="BMW display"><button data-size=wide>1440 × 540</button><button data-size=split>960 × 540</button></div>
<div class=group role=group aria-label="Wayline layout"><button data-mode=both>Compare</button><button data-mode=full>Instruments</button><button data-mode=map>With map</button></div>
</div></header>
<main><nav aria-label="Layouts"></nav><section>
<div class=head><h2 id=title></h2><div class=tools><button class=pill id=pick>Save choice</button><div class=arrows><button id=prev aria-label="Previous layout">←</button><button id=next aria-label="Next layout">→</button></div></div></div>
<p id=desc></p><div id=photos></div>
<aside><div><b>Down</b> Open the layout picker</div><div><b>Turn</b> Preview the next layout</div><div><b>Right</b> Switch between the map and instruments</div><div><b>Press</b> Save the preview &nbsp; · &nbsp; <b>Left</b> Cancel</div></aside>
<p class=note>In Drive, turn to select 30, 60 or 120 seconds of history. Press to see the trip. Power and recovery peaks cover 60 seconds at every zoom level.</p>
<div class=head><p id=picks aria-live=polite></p><button id=copy class=pill>Copy choices</button></div>
</section></main>
<footer><p>Native desktop simulator &nbsp; · &nbsp; Same motorway replay in every frame &nbsp; · &nbsp; Illustrative vehicle data</p>
<p>← → &nbsp; Browse &nbsp; · &nbsp; Click an image to enlarge</p></footer>
<dialog><figcaption></figcaption><img alt=""></dialog>
<script>
const options=${JSON.stringify(layouts)},refs=${JSON.stringify(refs)},images=${JSON.stringify(files)}
const $=s=>document.querySelector(s),all=s=>[...document.querySelectorAll(s)]
const saved=new Set()
let index=Math.max(0,options.findIndex(x=>x[0]===location.hash.slice(1).toUpperCase())),view='both',size='wide'
try{for(const i of JSON.parse(localStorage.getItem("driveChoices58")||'[]'))if(options[i])saved.add(i)}catch{}
options.forEach(([id,title],i)=>{
 if(i===0||i===5){
 const h=document.createElement('small');h.textContent=i?'More layouts':'Panoramic';$('nav').append(h)}
 const a=document.createElement('button')
 a.innerHTML='<b>'+id+'</b>'+title+'<i aria-hidden=true></i>';a.onclick=()=>show(i)
 $('nav').append(a)
})
function enlarge(image,title){
 const dlg=$('dialog');$('dialog img').src=image.src;$('dialog img').alt=title;$('dialog figcaption').textContent=title+'   ·   Click to close';dlg.showModal()
}
$('dialog').onclick=()=>$('dialog').close()
function sync(){
 $('#pick').textContent=saved.has(index)?'✓ Saved':'Save choice'
 $('#pick').setAttribute('aria-pressed',saved.has(index))
 all('nav i').forEach((e,i)=>e.textContent=saved.has(i)?'✓':'')
 $('#picks').textContent=saved.size?'My choices   ·   '+[...saved].map(i=>options[i][0]+' '+options[i][1]).join('   /   '):'Save layouts here to build a shortlist.'
 $('#copy').hidden=!saved.size;$('#copy').textContent='Copy choices'
}
$('#pick').onclick=()=>{if(saved.has(index))saved.delete(index);else saved.add(index);try{localStorage.setItem('driveChoices58',JSON.stringify([...saved]))}catch{}sync()}
$('#copy').onclick=async()=>{
 try{await navigator.clipboard.writeText($('#picks').textContent);$('#copy').textContent='Copied'}
 catch{const r=document.createRange();r.selectNodeContents($('#picks'));const s=getSelection();s.removeAllRanges();s.addRange(r);$('#copy').textContent='Press Ctrl+C'}
}
function show(pos){
 index=(pos+options.length)%options.length
 const [key,title,note]=options[index]
 $('#title').innerHTML='<b>'+key+'</b> &nbsp; '+title
 $('#desc').textContent=note
 $('#photos').className=(view==='both'?'':'single ')+size
 all('nav button').forEach((b,i)=>{b.setAttribute('aria-pressed',index===i);if(i===index&&innerWidth<900)b.parentNode.scrollLeft=b.offsetLeft-18})
 all('[data-mode]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.mode===view))
 all('[data-size]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.size===size))
 $('#photos').replaceChildren()
 for(const m of ['full','map']){
   if(view!=='both'&&view!==m)continue
   const map=m==='map'
   const display=size==='wide'?'Full iDrive display':'BMW split screen'
   const label=(map&&key==='K'?'L · ':'')+(map?'With map':'Instruments')
   const f=document.createElement('figure')
   f.innerHTML='<figcaption>'+label+'<small>'+display+'</small></figcaption><button><img alt=""></button>'
   const img=f.querySelector('img');img.src=images[refs[size+key+(map?'-map':'')]]
   img.alt=title+'  /  '+display+'  /  '+label;f.querySelector('button').onclick=()=>enlarge(img,img.alt)
   $('#photos').append(f)
 }
 sync()
}
$('#prev').onclick=()=>show(index-1);$('#next').onclick=()=>show(index+1)
all('[data-mode]').forEach(b=>b.onclick=()=>{view=b.dataset.mode;show(index)})
all('[data-size]').forEach(b=>b.onclick=()=>{size=b.dataset.size;show(index)})
addEventListener('keydown',e=>{if($('dialog').open||e.altKey||e.ctrlKey||e.metaKey)return
 if(['ArrowLeft','ArrowRight'].includes(e.key)){e.preventDefault();show(index+(e.key==='ArrowLeft'?-1:1))}
})
show(index)
</script></html>`
const filename=path.join(output,'Wayline-Drive.html')
fs.writeFileSync(filename,viewer)

async function render(){
 const browser=await chromium.launch({headless:true,...(process.env.EDGE?{channel:'msedge'}:{})})
 try{
 const page=await browser.newPage({viewport:{width:1680,height:960}})
 const errors=[]
 page.on('pageerror',e=>errors.push(String(e)))
 await page.goto(pathToFileURL(path.resolve(filename)).href)
 await page.locator('nav button').nth(1).click()
 await page.locator('#pick').click()
 if(!(await page.locator('#picks').innerText()).includes('M Orbit'))throw Error('Shortlist')
 for(const size of modes){
  await page.locator('[data-size='+size+']').click()
  for(const [i] of layouts.entries()){
   await page.locator('nav button').nth(i).click()
   const widths=await page.locator('#photos img').evaluateAll(xs=>Promise.all(xs.map(async x=>{await x.decode();return x.naturalWidth})))
   if(widths.length!==2||widths.some(w=>w!==(size==='split'?960:1440)))throw Error('Image '+size+': '+i)
  }
 }
 await page.locator('[data-mode=map]').click()
 await page.locator('#photos button').click()
 await page.keyboard.press('Escape')
 await page.setViewportSize({width:390,height:844})
 await page.keyboard.press('ArrowRight')
 if(await page.evaluate(()=>document.documentElement.scrollWidth>innerWidth+1))throw Error('Mobile overflow')
 if(errors.length)throw Error(errors.join('\n'))
 console.log('PASS review, 64 frames, two sizes, map, shortlist, zoom, mobile')
 const grid=await browser.newPage({viewport:{width:2180,height:1050}})
 for(const size of modes){
   const width=size==='wide'?2120:1816
   await grid.setViewportSize({width,height:1000})
   const doc=`<!doctype html><html lang=en><meta charset=utf-8><style>${palette}
   body{padding:44px 58px 38px;background:linear-gradient(166deg,#091e35,#060e1b 21%)}header,article,footer{display:flex;gap:26px}
   header{align-items:flex-end;justify-content:space-between;margin:0 0 30px}h1{font-size:51px}header small{color:#90d8f6;font-size:21px}
   article{border-top:1px solid #25405d;padding:18px 0 24px}figure{flex:1;min-width:0}figcaption{font-size:27px;margin-bottom:13px;letter-spacing:.01em}b{display:inline-block;min-width:48px}
   img{border-radius:4px;box-shadow:0 0 0 1px #2b465f}footer{justify-content:space-between;color:#9cbbcf;font-size:23px;margin-top:5px}
   </style><header><h1>Drive &nbsp; / &nbsp; Five layouts</h1><small>${size==='wide'?'1440 × 540 &nbsp; · &nbsp; Full display':'960 × 540 &nbsp; · &nbsp; BMW split screen'}</small></header>`+
      layouts.slice(0,5).map(([id,name])=>'<article>'+states.map(v=>'<figure><figcaption><b>'+(id==='K'&&v?'L':id)+'</b>'+name+(v?' &nbsp; · &nbsp; With map':'')+'</figcaption><img src="'+files[refs[size+id+v]]+'"></figure>').join('')+'</article>').join('')+
      '<footer><span>Jog down to browse &nbsp; · &nbsp; Right to switch map &nbsp; · &nbsp; Press to save</span><span>Simulator replay &nbsp; / &nbsp; BMW i3</span></footer></html>'
   await grid.setContent(doc);await grid.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
   await grid.screenshot({path:path.join(output,'Drive-'+size+'.png'),fullPage:true})
 }
 }finally{await browser.close()}
}
render().catch(e=>{console.error(e);process.exitCode=1})
