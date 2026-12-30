// Side-by-side inspection sheet. Both crops on a side come from its original
// full image. One uniform scale per image. No retouching or re-lighting.
const fs = require('fs')
const path = require('path')
const {pathToFileURL} = require('url')
const {floor,readPoints} = require('./floor.cjs')
const {chromium} = require(process.env.PW || 'playwright')
const input = process.argv[2], dir = path.resolve(process.argv[3] || 'output/wayline-studio')
const preview=process.argv.includes('--proof-only')
if(!input)throw Error('Pass a rendered body-054.png first')
fs.mkdirSync(dir,{recursive:true})
function source(file){
  const buffer=fs.readFileSync(file)
  return {uri:'data:image/png;base64,'+buffer.toString('base64'),w:buffer.readUInt32BE(16),h:buffer.readUInt32BE(20)}
}
const previous=process.argv.find(a=>a.startsWith('--previous='))?.slice(11)
const sources=[source(previous||'assets/i3-front.png'),source(input)]
const points=[previous?readPoints(previous):[[880,891],[191,851],[1610,810],[979,761]],readPoints(input)]
if((!previous&&sources[0].w!==1752)||sources.slice(previous?0:1).some(s=>Math.abs(s.w/s.h-784/358)>.005))
  throw Error('Unexpected camera or reference image')
const shots=[
  ['Body and paint','54°',1.955, [[883,451,1880],[392,178,704]]],
  ['Near headlight','01',2.07, [[662,453,346],[310,172,129.5]]],
  ['Far headlight','02',2.07, [[153,456,320],[120,173,119.8]]],
  ['Front bumper','03',2.72, [[377,631,835],[186,240,313]]],
  ['Bonnet and lighting','04',1.75, [[462,492,1050],[221,192,389]]],
]
function panel(shot,side){
  const ref=sources[side], [x,y,width]=shot[3][previous?1:side]
  const z=side===0&&!previous?1:ref.w/784, height=width/shot[2]
  const left=50-100*x/width, top=50-100*y/height
  const w=ref.w*100/(width*z)
  return '<div class="crop '+(side?'right':'left')+'" style="aspect-ratio:'+shot[2]+'">'
    +(shot[1]==='54°'?floor('ground'+side,points[side],x,y,width,height,side===0&&!previous?2.67:1):'')
    +'<img alt="'+shot[0]+'" src="#'+side+'" style="width:'+w+'%;left:'+left+'%;top:'+top+'%"></div>'
}
const columns='<div class="columns"><div>'+(previous?'Earlier 3D render':'Generated reference')+'</div><div>Updated 3D render</div></div>'
const item=i=>'<section id="row'+i+'"><header><span>'+shots[i][1]+'</span>'+shots[i][0]+'</header><div class="grid">'+panel(shots[i],0)+panel(shots[i],1)+'</div></section>'
const css=`
  *{box-sizing:border-box}body{background:#060e1b;color:#f1f7ff;margin:0;
  font-family:"Segoe UI",Arial,sans-serif}main{width:1440px;padding:14px 20px 19px;margin:0 auto}
  .grid,.columns{display:grid;grid-template-columns:1fr 1fr;gap:3px}
  .columns{font-size:24px;font-weight:600;letter-spacing:-.55px;margin:0 0 5px}
  .columns div{padding:6px 0 6px 15px;border-left:3px solid #859db8}
  .columns div:last-child{border-color:#24c9ff}
  header{display:flex;align-items:center;gap:13px;font-size:18px;height:45px;color:#dfeaf6;font-weight:500}
  header span{color:#61d6ff;letter-spacing:.7px;font-size:15px;font-variant-numeric:tabular-nums;font-weight:600}
  .crop{position:relative;overflow:hidden;background:linear-gradient(158deg,#182d45,#0f2036 59%,#14263e)}
  #row0 .crop{background:radial-gradient(ellipse at 47% 46%,#214266,#0e2037 70%,#091827)}
  img{position:absolute;height:auto;display:block;max-width:none}
  footer{font-size:14px;color:#94abc5;margin-top:17px;letter-spacing:.08px}
  @media(max-width:1440px){main{width:100%;padding:12px}.columns{font-size:clamp(14px,2.1vw,23px)}}
  @page{size:1440px 1830px;margin:0}
`
const doc='<!doctype html><html lang="en"><meta charset="utf-8"><title>Wayline | i3 lighting study</title><style>'+css+'</style><main>'+columns+[0,1,2,3,4].map(item).join('')+
'<footer>Wayline &nbsp; · &nbsp; BMW i3 LCI &nbsp; · &nbsp; Both headlight details are crops of the full views above.</footer></main>'+
'<script>const src='+JSON.stringify(sources.map(s=>s.uri))+'; for (const img of document.images) img.src=src[Number(img.getAttribute("src").slice(1))]</script></html>'
const html=path.join(dir,'i3-comparison.html')
fs.writeFileSync(html,doc)
;(async()=>{
  const browser=await chromium.launch({channel:'msedge',headless:true})
  try{
    const page=await browser.newPage({viewport:{width:1440,height:2020},deviceScaleFactor:1})
    await page.goto(pathToFileURL(html).href)
    await page.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
    const shoot=async(name)=>page.locator('main').screenshot({path:path.join(dir,name+'.png'),timeout:45000})
    const show=async (rows,note=false)=>page.evaluate(({rows,note})=>{
      for(const [i,e] of [...document.querySelectorAll('section')].entries())e.hidden=!rows.includes(i)
      document.querySelector('footer').hidden=!note
    },{rows,note})
    if(preview)await show(previous?[0,1,2]:[0,1,2,4])
    await shoot('comparison')
    if(preview)return
    await show([0]);await shoot('view-54')
    await show([1,2]);await shoot('headlights')
    await show([3]);await shoot('bumper')
    await show([4]);await shoot('bonnet')
    const large=await browser.newPage({viewport:{width:1440,height:2020},deviceScaleFactor:2})
    await large.goto(pathToFileURL(html).href)
    await large.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
    await large.locator('main').screenshot({path:path.join(dir,'comparison-2x.png'),timeout:45000})
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
