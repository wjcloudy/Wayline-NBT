// Exercise the offline guide using only local files. Optional first argument
// selects an extracted phone kit's START.html or the single-file walkthrough.
const {chromium}=require(process.env.PW||'playwright');
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
(async()=>{
 const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:{})});
 try{
  const page=await browser.newPage({viewport:{width:1440,height:984},locale:'en-GB',colorScheme:'light'});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  page.on('requestfailed',r=>errors.push(r.url().slice(0,200)));
  await page.route(/^https?:/i,r=>r.abort());
  page.setDefaultTimeout(4500);
  const source=process.argv[2]||path.join(__dirname,'../previews/auto/index.html');
  await page.goto(pathToFileURL(path.resolve(source)).href);
  async function check(){
   await page.evaluate(async()=>{await Promise.all([...document.images].map(img=>img.decode()))});
   const overflow=await page.evaluate(()=>[...document.querySelectorAll('html,body,nav,section,button,.card,.side,.stop,.glass,.chips,.readings')]
     .filter(el=>el.clientWidth&&el.scrollWidth>el.clientWidth+1).map(el=>el.id||el.className||el.tagName));
   assert.deepEqual(overflow,[]);
  }
  const txt=id=>page.locator('#'+id).innerText();
  const use=async (group,value)=>{
    const button=page.locator('[data-'+group+'="'+value+'"]');
    await button.click();
    assert.equal(await button.getAttribute('aria-pressed'),'true');
    await check();
  };
  const action=page.locator('#act');
  await check();
  assert.equal(await txt('arrival'),'62%');
  assert.match(await txt('summary'),/3 free/);
  if(process.env.CAPTURE)await page.screenshot({path:process.env.CAPTURE});
  await action.click();
  assert.equal(await txt('act'),'Remove');
  assert.match(await txt('summary'),/No charge needed/);
  assert.doesNotMatch(await txt('summary'),/→/);
  await action.click();
  assert.equal(await txt('act'),'Add stop');
  await use('sample','low');assert.equal(await txt('now'),'25%');assert.equal(await txt('arrival'),'20%');
  assert.match(await txt('charge-time'),/54%.*18 min/);
  await action.click();assert.match(await txt('charge-time'),/45%.*14 min/);
  assert.equal(await txt('act'),'Remove');
  await action.click();assert.equal(await txt('act'),'Add stop');assert.equal(await txt('now'),'25%');
  await use('sample','busy');assert(await action.isHidden());
  assert.equal(await txt('now'),'67.3%');
  await page.keyboard.press('ArrowRight');
  assert.match(await txt('summary'),/Availability unknown/);
  await action.click();assert.equal(await txt('act'),'Remove');
  assert.match(await txt('summary'),/Availability unknown/);
  await action.click();assert.equal(await txt('act'),'Add stop');
  await use('sample','lost');
  assert.equal(await txt('act'),'Route here');assert.equal(await txt('now'),'—');assert.equal(await txt('arrival'),'—');
  assert.doesNotMatch(await txt('summary'),/arrival/);
  await action.click();assert.match(await txt('outcome'),/destination/);
  await use('sample','live');
  for(const [width,height] of [[1440,540],[960,540],[820,375],[412,915],[360,740],[320,675]]){
   await page.setViewportSize({width,height});
   await check();
   for(const marker of ['i3','arrow']){
     await use('vehicle',marker);
     for(const kind of ['960','680','800','1440']){
       await use('map',kind);
       const shot=await page.locator('#map').evaluate(el=>[el.naturalWidth,el.naturalHeight,el.alt]);
       assert.deepEqual(shot.slice(0,2),[Number(kind),kind==='800'?480:540]);
       assert.equal(shot[2].includes('High-angle'),marker==='i3');
     }
   }
   if(width===412&&process.env.MOBILE){
      await page.evaluate(()=>window.scrollTo(0,0));await page.screenshot({path:process.env.MOBILE});
   }
  }
  for(const [group,keys] of Object.entries({curve:['air-study','connection','charge-card'],widget:['offline','widget'],car:['send-data','sharing']})){
   for(const key of keys)await use(group,key);
  }
  await use('sample','busy');await use('sample','unknown');await use('sample','lost');
  assert.deepEqual(errors,[]);
  console.log('PASS offline walkthrough, 8 charger states, 8 map views, 6 widths, keyboard and stop actions');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
