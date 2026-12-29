// Headless verification of the offline gallery, including file:// deep links.
const {chromium}=require(process.env.PW||'playwright');
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
(async()=>{
 const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:{})});
 try{
  const p=await browser.newPage({viewport:{width:1440,height:942}});
  const errors=[];
  p.on('pageerror',e=>errors.push(e.message));
  p.on('requestfailed',r=>errors.push(r.url()));
  await p.goto(pathToFileURL(path.join(__dirname,'..','previews/index.html')).href+'#arrow');
  const check=async (name)=>{
    const [file,w,h]=await p.locator('#frame').evaluate(async img=>{
      await img.decode();return [img.getAttribute('src'),img.naturalWidth,img.naturalHeight]
    });
    assert.equal(h,540);
    assert.equal(w,file.startsWith('compact-')?960:1440);
    if(name)assert.equal(file,name+'.png');
    return file;
  };
  await check('lanes');
  await p.keyboard.press('m');await check('lanes-i3');
  await p.click('#arrow');await check('lanes');
  await p.keyboard.press('c');await check('compact-lanes');
  await p.click('#bmw');await check('compact-lanes-i3');
  await p.keyboard.press('c');await check('lanes-i3');
  await p.keyboard.press('ArrowRight');await check('north-up-i3');
  await p.keyboard.press('m');await check('north-up');
  await p.keyboard.press('m');
  const files=new Set();
  for(const group of await p.locator('#groups button').all()){
    await group.click();
    for(const button of await p.locator('#shelf button').all()){
       await button.click();files.add(await check());
       if(await p.locator('#compare').isVisible()){
           await p.click('#arrow');files.add(await check());await p.click('#bmw');
       }
    }
  }
  for(const [width,height] of [[320,620],[760,445],[1440,540],[1440,942]]){
    await p.setViewportSize({width,height});
    await p.keyboard.press('c');await p.keyboard.press('m');
    await check();
    assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  }
  if(process.env.CAPTURE){
    await p.evaluate(()=>{location.hash='arrow'});
    await p.waitForFunction(()=>document.querySelector('#frame').getAttribute('src')==='lanes.png');
    await p.evaluate(()=>scrollTo(0,0));
    await p.screenshot({path:process.env.CAPTURE});
  }
  assert.deepEqual(errors,[]);
  assert.equal(files.size,62);
  assert(files.has('send-data.png')&&files.has('sharing.png'));
  console.log('PASS',files.size,'images, marker and width switch, keyboard, deep links and mobile layout');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
