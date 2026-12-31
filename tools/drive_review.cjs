// A local, self-contained comparison of native screenshots. No generated artwork.
const fs = require('fs')
const path = require('path')
const {pathToFileURL} = require('url')
const {chromium} = require(process.env.PW || 'playwright')
const output = process.env.WAYLINE_OUTPUT || 'output/wayline-drive'
const shots = process.env.WAYLINE_PREVIEWS || 'build/cockpit/captures'
fs.mkdirSync(output,{recursive:true})

const screens=[
  ['A1','Road','Default instruments with the speed and trip figures on the right.'],
  ['M1','Map','Jog Right to switch between the map and your instruments.'],
  ['A4','Panorama','Optional instruments with central speed and a wide power trace.']
]
const settings=[
  ['config-A1','Instruments','In Drive, jog Down to open Settings at Instruments.'],
  ['config-A4','Save Panorama','Press, turn to A4 and press to save. Press BACK to return to Drive.']
]
const sizes={wide:1440,split:960}
const data={}
for(const [size,width] of Object.entries(sizes)){
  data[size]={}
  for(const [id] of [...screens,...settings]){
    const url=path.join(shots,'drive-'+size+'-'+id+'.png')
    const png=fs.readFileSync(url)
    if(png.readUInt32BE(16)!==width||png.readUInt32BE(20)!==540)throw Error(url)
    data[size][id]='data:image/png;base64,'+png.toString('base64')
  }
}
const palette=`
*{box-sizing:border-box}html{color-scheme:dark;--muted:#94b2c9;--white:#f6faff;--ice:#6ddcfd;--line:#244059;font-family:"Segoe UI",Arial,sans-serif;color:var(--white);background:#060e1b}
body,h1,h2,h3,p,figure{margin:0}body{letter-spacing:.005em}button{font:inherit;cursor:pointer;background:none;color:var(--muted);border:none}
h1,h2{font-weight:550;letter-spacing:-.025em}small,.kicker{font-size:12px;color:var(--ice);text-transform:uppercase;font-weight:650;letter-spacing:.17em}
small{color:var(--muted)}img{display:block;width:100%;height:auto;border-radius:6px}
button:focus-visible{outline:2px solid #fff;outline-offset:2px}
button:hover{color:white;background:#18314a}button[aria-pressed=true]{color:#fff;box-shadow:inset 0 1px #75cfff9c,inset 0 0 0 1px #479ad86b;background:linear-gradient(170deg,#204867,#102e4c 70%)}
b,em{color:var(--ice);font-weight:600;font-style:normal}
`
const pageCSS=`
body{max-width:1512px;margin:auto;padding:28px 36px 40px;background:radial-gradient(800px 280px at 15% -2%,#0c2744,transparent)}
header,.switches,figcaption,nav,summary,footer{display:flex;align-items:center;gap:14px}
header,summary,footer{justify-content:space-between}
h1{font-size:clamp(28px,3vw,41px);font-weight:520;line-height:1.15;margin-top:6px}
.switches,nav{gap:4px}.switches{padding:4px;border:1px solid #22405f;background:#051224;border-radius:13px}
button{padding:11px 18px;border-radius:9px;font-size:16px;min-height:44px}
nav{margin:19px 0;padding-top:17px;border-top:1px solid var(--line)}nav b{margin-right:7px}
p,figcaption,footer{color:#b4cce1;font-size:17px;line-height:1.45}
figcaption{margin:14px 0 4px;flex-wrap:wrap;gap:5px 14px}
figcaption strong{font-size:20px;font-weight:600;color:white}
img{outline:1px solid #2b4866;box-shadow:0 10px 38px #02060c66;max-width:100%;height:auto;cursor:zoom-in}
#hero{margin:auto}body[data-view=split] #hero{max-width:960px}
details{padding:20px 0 8px;margin-top:24px;border-block:1px solid var(--line)}
summary{cursor:pointer;padding:0 0 12px;list-style:none;color:#dbeaff;font-size:19px}
summary:after{content:'+';font-size:26px;color:var(--ice)}details[open] summary:after{content:'−'}
.config{display:grid;grid-template-columns:1fr 1fr;gap:22px 26px;margin:10px 0 18px}
.config figcaption{font-size:16px}footer{margin-top:21px;color:var(--muted);font-size:14px}
dialog{background:#030b14;padding:0;border:0;max-width:99vw;max-height:98vh;overflow:auto}dialog::backdrop{background:#01050aeb}dialog img{width:auto;max-width:none;cursor:zoom-out}
@media(max-width:760px){body{padding:18px 14px}header,footer{flex-direction:column;align-items:flex-start}nav{flex-wrap:wrap}
button{padding:9px 11px;font-size:15px}.config{grid-template-columns:1fr}figcaption{font-size:15px}h1{font-size:29px}summary{font-size:17px}}
`
const html=`<!doctype html><html lang="en-GB"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Drive · NBT EVO</title><style>${palette}${pageCSS}</style></head><body>
<header><div><span class="kicker">BMW i3 &nbsp; · &nbsp; NBT EVO</span><h1>Drive</h1></div>
<div class="switches" aria-label="BMW display"><button data-size="wide">Full width</button><button data-size="split">Split screen</button></div></header>
<nav aria-label="Screens">${screens.map(([id,title])=>'<button data-screen="'+id+'"><b>'+id+'</b>'+title+'</button>').join('')}</nav>
<figure id="hero"><img tabindex="0" role="button"><figcaption aria-live="polite"><strong></strong><span></span></figcaption></figure>
<details><summary>Change the instrument layout</summary><div class="config">
${settings.map(([id,label,caption])=>'<figure><img tabindex="0" role="button" data-config="'+id+'" alt="'+label+'"><figcaption>'+caption+'</figcaption></figure>').join('')}
</div></details>
<footer><span>Native simulator &nbsp;·&nbsp; Sample data &nbsp;·&nbsp; <span id="dims"></span></span>
<span>Select an image to inspect it at its original size.</span></footer>
<dialog aria-label="Full-size capture"><img alt="Select to close"></dialog>
<script>
const images=${JSON.stringify(data)}, options=${JSON.stringify(screens)}
const $=s=>document.querySelector(s), all=s=>[...document.querySelectorAll(s)]
let size='wide', index=Math.max(0,options.findIndex(o=>o[0]===location.hash.slice(1).toUpperCase()))
function show(){
  const [id,title,caption]=options[index]
  document.body.dataset.view=size
  for(const button of all('[data-size]'))button.setAttribute('aria-pressed',button.dataset.size===size)
  for(const button of all('[data-screen]'))button.setAttribute('aria-pressed',button.dataset.screen===id)
  for(const img of all('[data-config]'))img.src=images[size][img.dataset.config]
  $('#hero img').src=images[size][id]
  $('#hero img').alt=title+' on the '+(size==='wide'?'full display':'split screen')
  $('#hero strong').textContent=id+'  ·  '+title
  $('#hero span').textContent=caption
  $('#dims').textContent=(size==='wide'?1440:960)+' × 540'
}
for(const [i,button] of all('[data-screen]').entries())button.onclick=()=>{index=i;show()}
for(const button of all('[data-size]'))button.onclick=()=>{size=button.dataset.size;show()}
const zoom=$('dialog')
for(const img of all('figure img')){
  img.onclick=()=>{zoom.querySelector('img').src=img.src;zoom.showModal();zoom.scrollTo(0,0)}
  img.onkeydown=e=>{if(e.key==='Enter'||e.key===' '){e.preventDefault();img.click()}}
}
zoom.onclick=()=>zoom.close()
addEventListener('keydown',e=>{
  if(zoom.open||e.ctrlKey||e.altKey||e.metaKey||!['ArrowLeft','ArrowRight'].includes(e.key))return
  index=(index+(e.key==='ArrowLeft'?-1:1)+options.length)%options.length
  show()
})
show()
</script></body></html>`
const filename=path.join(output,'Wayline-Drive.html')
fs.writeFileSync(filename,html)

async function render(){
  const browser=await chromium.launch({headless:true,...(process.env.EDGE?{channel:'msedge'}:{})})
  try{
    const page=await browser.newPage({viewport:{width:1520,height:900}})
    const errors=[]
    page.on('pageerror',e=>errors.push(String(e)))
    await page.goto(pathToFileURL(path.resolve(filename)).href)
    await page.locator('summary').click()
    for(const [size,width] of Object.entries(sizes)){
      await page.locator('[data-size='+size+']').click()
      for(const [id] of screens){
        await page.locator('[data-screen='+id+']').click()
        const widths=await page.locator('figure img').evaluateAll(xs=>Promise.all(xs.map(async x=>{await x.decode();return x.naturalWidth})))
        if(widths.length!==3||widths.some(w=>w!==width))throw Error('Image '+size+' '+id)
        if(!(await page.locator('#hero strong').innerText()).includes(id))throw Error('Wrong view')
      }
      await page.locator('#hero img').click()
      if(!await page.locator('dialog').isVisible())throw Error('Zoom')
      await page.keyboard.press('Escape')
      await page.setViewportSize({width:360,height:780})
      if(!await page.evaluate(()=>document.body.scrollWidth<=innerWidth))throw Error('Small viewer overflows')
      await page.setViewportSize({width:1520,height:900})
      const grid=await browser.newPage({viewport:{width:width+72,height:910}})
      const content=screens.map(([id,title,caption])=>'<figure><figcaption><b>'+id+'</b><strong>'+title+'</strong><span>'+caption+'</span></figcaption><img src="'+data[size][id]+'"></figure>').join('')
      const doc=`<!doctype html><html lang="en-GB"><meta charset="utf-8"><style>${palette}${pageCSS}
        header{padding:4px 0 18px;border-bottom:1px solid var(--line)}
        header small{font-size:16px}figure{break-inside:avoid}figcaption{margin:24px 0 13px}
        figcaption strong,figcaption b{font-size:24px}figcaption span{margin-left:auto}
        footer{border-top:1px solid var(--line);padding-top:18px;font-size:16px}</style>
        <header><h1>Drive</h1><small>BMW i3 &nbsp; · &nbsp; ${size==='wide'?'Full width':'Split screen'} &nbsp; · &nbsp; ${width} × 540</small></header>
        ${content}<footer><span><b>Down</b> &nbsp; Instruments &nbsp; / &nbsp; Press to edit, turn to compare, press to save.</span><span>Simulated readings</span></footer></html>`
      await grid.setContent(doc)
      await grid.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
      if(!await grid.evaluate(w=>[...document.images].every(i=>i.clientWidth===w&&i.clientHeight===540),width))throw Error('Sheet scaling')
      await grid.screenshot({path:path.join(output,'Drive-'+size+'.png'),fullPage:true})
      await grid.close()
    }
    if(errors.length)throw Error(errors.join(' '))
    console.log('PASS original-size sheets, both viewer widths, instrument settings and zoom')
  }finally{await browser.close()}
}
render().catch(e=>{console.error(e);process.exitCode=1})
