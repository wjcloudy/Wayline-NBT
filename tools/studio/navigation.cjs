// Assemble a static review from raw simulator screenshots. Only the
// detail sheets enlarge parts of a frame, using the same scale on both axes.
const fs = require('fs')
const path = require('path')
const {chromium} = require(process.env.PW || 'playwright')
const {pathToFileURL} = require('url')
const [output, shots, earlier] = process.argv.slice(2)
if (!output || !shots || !earlier) throw Error('Pass output, replay and previous screenshot folders')
const dir=path.resolve(output)
fs.mkdirSync(dir,{recursive:true})
const file=(folder,name)=>path.resolve(folder,name+'.png')
const sourceNames={
  'full-i3':'lanes-i3','split-i3':'compact-lanes-i3',
  'full-arrow':'lanes','split-arrow':'compact-lanes',
  'full-plan':'north-up-i3','split-plan':'compact-north-up-i3'
}
function read(folder,name) {
  const source=sourceNames[name]&&fs.existsSync(file(folder,sourceNames[name]))?sourceNames[name]:name
  const data=fs.readFileSync(file(folder,source))
  const width=data.readUInt32BE(16)
  if (![960,1440].includes(width)||data.readUInt32BE(20)!==540) throw Error(name+' is not a simulator frame')
  return {data,width}
}
const views=['i3','arrow','plan']
for(const view of views) for(const size of ['full','split']) {
  const name=size+'-'+view
  const {width,data}=read(shots,name)
  if (width!==(size==='full'?1440:960)) throw Error(name+' has the wrong width')
  fs.writeFileSync(file(dir,name),data)
}
function panel(folder,name,label,span=304,map=false) {
  const {data,width}=read(folder,name)
  const compact=width===960
  const x=map?(compact?304.5:414):(compact?786:1122)
  const y=map?(compact?303.75:380):(compact?246:303)
  const scale=456/(span*(compact ? .75 : 1))
  const src='data:image/png;base64,'+data.toString('base64')
  const half=span===456?146:204
  return '<section><p>'+label+'</p><div class="panel" style="height:'+(2*half)+'px"><img src="'+src+'" style="transform:translate(228px,'+half+'px) scale('+scale+') translate(-'+x+'px,-'+y+'px)"></div></section>'
}
const style=`<style>
*{box-sizing:border-box}body{padding:0;margin:0;color:#f6faff;background:#040d19;font:18px/1.35 "Segoe UI",sans-serif}
main{margin:0 auto;max-width:1500px;padding:22px 24px 36px}
p{margin:0 0 15px;color:#acc7df}a{color:#78dfff}
h1,h2{font-weight:500;letter-spacing:-.02em;margin:0 0 9px}
h1{font-size:34px}h2{font-size:24px;margin-top:32px}
header{font-size:14px;text-transform:uppercase;letter-spacing:.17em;color:#65d6ff;margin-bottom:7px}
main img{display:block;max-width:100%;height:auto;outline:1px solid #183854}
figure{margin:0 0 32px}figcaption{margin:0 0 10px;color:#b4c9de}
article{padding:0 24px 24px;width:1464px}
.row{display:grid;grid-template-columns:repeat(3,456px);gap:24px}
.row p{display:flex;justify-content:space-between;align-items:baseline;margin:18px 0 10px;color:#eef6ff;font-weight:500;font-size:22px}
small{color:#89bddb;font-size:16px;font-weight:400}
.panel{overflow:hidden;width:456px;height:408px;outline:1px solid #193550}
.panel img{display:block;transform-origin:0 0}
</style>`
async function sheet(page,name,rows) {
  await page.setContent('<!doctype html><meta charset="utf-8">'+style+'<article>'+rows.map(cells=>'<div class="row">'+cells.join('')+'</div>').join('')+'</article>')
  await page.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
  await page.locator('article').screenshot({path:file(dir,name)})
}
function figure(name,label) {
  return '<figure><figcaption>'+label+'</figcaption><a href="'+name+'.png"><img src="'+name+'.png" alt="'+label+'"></a></figure>'
}
;(async()=>{
  const browser=await chromium.launch({channel:'msedge',headless:true})
  try{
    const page=await browser.newPage({viewport:{width:1500,height:1200}})
    await sheet(page,'map-detail',['arrow','i3'].map(marker=>{
      const label=marker==='i3'?'i3':'arrow'
      return [
        panel(earlier,marker==='i3'?'lanes-i3':'lanes','Previous '+label+'<small>1440 × 540</small>',192,true),
        panel(shots,'full-'+marker,'Updated '+label+'<small>1440 × 540</small>',192,true),
        panel(shots,'split-'+marker,'Updated '+label+'<small>960 × 540</small>',192,true)
      ]
    }))
    await sheet(page,'lane-detail',['full','split'].map(size=>{
      const wide=size==='full',tag='<small>'+(wide?'1440 × 540':'960 × 540')+'</small>'
      return [
        panel(earlier,(wide?'':'compact-')+'lanes-i3','Previous i3'+tag),
        panel(shots,size+'-i3','Updated i3'+tag),
        panel(shots,size+'-arrow','Updated arrow'+tag)
      ]
    }))
    await sheet(page,'junctions',['full','split'].map(size=>{
      const tag='<small>'+(size==='full'?'1440 × 540':'960 × 540')+'</small>'
      return [
        panel(shots,size+'-left-three','Shared turn lane'+tag,456),
        panel(shots,size+'-right-four','Right turn'+tag,456),
        panel(shots,size+'-uturn','U-turn'+tag,456)
      ]
    }))
    const doc='<!doctype html><html lang="en-GB"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Wayline · Map and lanes</title>'+style+
      '<main><header>Wayline  /  NBT EVO  /  Linux simulator</header><h1>Map and lanes</h1>'+
      '<p>The same exit in route replay. Select any image to open its PNG. The split view shows the Wayline area, with the remaining third reserved for iDrive.</p>'+
      '<h2>BMW i3</h2>'+figure('full-i3','Full screen · 1440 × 540')+figure('split-i3','Split screen · 960 × 540')+
      '<h2>Blue arrow</h2><p>On Journey press OPTION, press the controller, turn to choose a marker, then press to save.</p>'+
      figure('full-arrow','Full screen · 1440 × 540')+figure('split-arrow','Split screen · 960 × 540')+
      '<h2>Marker detail</h2>'+figure('map-detail','The position marker on the 3D map. Each image is enlarged from a simulator frame.')+
      '<h2>Lane detail</h2>'+figure('lane-detail','Enlarged from the earlier and updated simulator frames. Each column shows the same area of the lane panel.')+
      figure('junctions','Extra simulator tests with synthetic turn and lane data. Lane selection comes from the route. Wayline does not sense the vehicle’s lane.')+
      '<h2>North up</h2>'+figure('full-plan','Full screen · overhead camera')+figure('split-plan','Split screen · overhead camera')+'</main></html>'
    fs.writeFileSync(path.join(dir,'navigation.html'),doc)
    await page.goto(pathToFileURL(path.join(dir,'navigation.html')).href)
    for(const width of [1500,960,390]){
      await page.setViewportSize({width,height:900})
      const ok=await page.evaluate(()=>document.body.scrollWidth<=innerWidth && document.images.length===9 &&
        [...document.images].every(img=>img.complete && img.naturalWidth>0))
      if(!ok)throw Error('Check the review page at '+width)
    }
    console.log('PASS six raw frames, three detail sheets, three review widths')
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
