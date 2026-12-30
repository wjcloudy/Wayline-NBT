// Local review of the exterior from the baked cameras, with optional
// A/B comparison of the same patch of hatch glass. No relighting.
const fs=require('fs')
const path=require('path')
const {pathToFileURL}=require('url')
const {chromium}=require(process.env.PW||'playwright')
const {floor,readPoints}=require('./floor.cjs')
const [source,output,...parameters]=process.argv.slice(2)
if(!source||!output)throw Error('Pass a body render folder and an output folder')
const flag=name=>parameters.find(v=>v.startsWith('--'+name+'='))?.split('=').slice(1).join('=')
const prior=flag('previous'),standard=flag('i3'),sport=flag('i3s')
const dir=path.resolve(output)
fs.mkdirSync(dir,{recursive:true})
function png(folder,angle){
  return path.resolve(folder,'body-'+String(angle).padStart(3,'0')+'.png')
}
const styles=`
  *{box-sizing:border-box}
  body{margin:0;color:#f2f8ff;background:#060e1b;font-family:"Segoe UI",Arial,sans-serif}
  main{width:1440px;padding:14px 16px 16px}
  section{display:flex;gap:3px}
  section+section{margin-top:14px}
  article{flex-basis:0%;min-width:0}
  h1{margin:0 0 13px 0;font-size:23px;font-weight:600;letter-spacing:-.4px;
    border-left:3px solid #24c9ff;line-height:36px;padding-left:13px}
  .earlier h1{border-color:#86a1bd}
  .crop{position:relative;overflow:hidden;background:linear-gradient(146deg,#192f4b,#102138 60%,#132740)}
  .full{background:radial-gradient(ellipse at 47% 46%,#214266,#0e2037 70%,#091827)}
  img{position:absolute;height:auto;display:block;max-width:none}
`
let ix=0
function panel(title,p,x,y,w,h,whole=true,weight=1,prior=false){
  const id='shadow'+(++ix)
  const head=fs.readFileSync(p).subarray(0,24)
  if(Math.abs(head.readUInt32BE(16)/head.readUInt32BE(20)-784/358)>.005)
    throw Error('Unexpected render aspect ratio: '+p)
  const placement='width:'+784*100/w+'%;left:'+(50-x*100/w)+'%;top:'+(50-y*100/h)+'%'
  return '<article class="'+(prior?'earlier':'current')+'" style="flex-grow:'+weight+'"><h1>'+title+
    '</h1><div class="crop '+(whole?'full':'')+'" style="aspect-ratio:'+w+'/'+h+'">'+
    (whole?floor(id,readPoints(p),x,y,w,h):'')+
    '<img alt="" src="'+pathToFileURL(p).href+'" style="'+placement+'"></div></article>'
}
const at=a=>png(source,a)
const row=(...items)=>'<section>'+items.join('')+'</section>'
;(async()=>{
  const browser=await chromium.launch({channel:'msedge',headless:true})
  const prefix=path.join(dir,'review-'+process.pid+'.html')
  try{
    const page=await browser.newPage({viewport:{width:1440,height:1600},deviceScaleFactor:1})
    const save=async (file,markup)=>{
      const doc='<!doctype html><html lang="en"><meta charset="utf-8"><title>Wayline studio</title><style>'+styles+'</style><main>'+markup+'</main></html>'
      fs.writeFileSync(prefix,doc)
      await page.goto(pathToFileURL(prefix).href)
      await page.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
      await page.locator('main').screenshot({path:path.join(dir,file+'.png'),timeout:45000})
      console.log(file+'.png')
    }
    await save('rear',row(panel('BMW i3  ·  Rear three-quarter',at(303),392,178,662,368,true,662),
                          panel('Tailgate',at(270),392,178,410,368,true,410)))
    await save('rear-detail',row(panel('Tailgate glass and rear lamps',at(270),392,161,367,181,false)))
    if(prior){
      const patch=(label,folder,old)=>panel(label,png(folder,270),302,137,111,60,false,1,old)
      await save('rear-lenses',row(patch('Earlier glass',prior,true),patch('Updated glass',source,false)))
    }
    if(standard&&sport){
      const pair=(angle,width,height)=>row(...[standard,sport].map((folder,i)=>
        panel(i?'BMW i3s':'BMW i3',png(folder,angle),392,178,width,height)))
      await save('variants',pair(54,710,370)+pair(309,702,370))
      await save('profiles',pair(0,782,370))
    }
  }finally{
    if(fs.existsSync(prefix))fs.unlinkSync(prefix)
    await browser.close()
  }
})().catch(e=>{console.error(e);process.exitCode=1})
