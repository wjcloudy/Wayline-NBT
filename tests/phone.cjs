const { chromium } = require(process.env.PW || "playwright");
const { pathToFileURL } = require('url')
const fs = require('fs')
const assert = require('assert')
;(async()=>{
const b=await chromium.launch({channel:'msedge',headless:true})
try{
 const p=await b.newPage({viewport:{width:375,height:812},acceptDownloads:true})
 await p.goto(pathToFileURL(require('path').resolve('tools/traffic.html')).href)
 assert(await p.evaluate(()=>document.documentElement.scrollWidth<=375))
 await p.fill('#z','11')
 await p.click('button')
 assert((await p.innerText('output')).includes('after'))
 await p.fill('#z','24')
 const pending=p.waitForEvent('download',{timeout:5000})
 await p.click('button')
 const d=await pending
 assert.equal(d.suggestedFilename(),'m40.wltraf')
 const bytes=fs.readFileSync(await d.path())
 assert.equal(bytes.length,24)
 assert.equal(bytes.toString('ascii',0,8),'WLT40V01')
 assert(Math.abs(bytes.readUInt32LE(8)-Date.now()/1000)<10)
 assert.deepEqual([12,16,20].map(i=>bytes.readUInt32LE(i)),[1200,2400,17])
 console.log('PASS 375px phone layout, invalid segment, snapshot download and wire format')
}finally{await b.close()}
})()
