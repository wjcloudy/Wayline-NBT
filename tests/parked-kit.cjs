// Check from an extracted parked kit. No downloads, Android device or car.
const {chromium}=require(process.env.PW||'playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {pathToFileURL,fileURLToPath}=require('node:url');

(async()=>{
  const file=path.resolve(process.argv[2]||'release/PARKED.html');
  const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:{})});
  try{
    const p=await browser.newPage({colorScheme:'light'});
    const errors=[];
    p.on('pageerror',e=>errors.push(e.message));
    p.on('requestfailed',r=>errors.push(r.url()));
    await p.route(/^https?:/i,r=>r.abort());
    await p.goto(pathToFileURL(file).href);
    const local=await p.locator('a').evaluateAll(items=>items.map(i=>i.href).filter(i=>i.startsWith('file:')));
    for(const item of local)assert(fs.statSync(fileURLToPath(item)).isFile(),item);
    assert.equal(local.filter(x=>x.endsWith('.nbt')).length,1);
    assert.equal(local.filter(x=>x.endsWith('.apk')&&!x.includes('SIM')).length,1);
    assert.equal(local.filter(x=>x.endsWith('.pem')).length,1);
    assert(await p.locator('#arrow').isChecked());
    for(const [width,height] of [[1440,900],[960,540],[820,395],[412,915],[360,740],[320,675]]){
      await p.setViewportSize({width,height});
      for(const marker of ['car','arrow']){
        await p.click('label[for='+marker+']');
        const result=await p.evaluate(async()=>{
          await Promise.all([...document.images].map(image=>image.decode()));
          const images=[...document.images].filter(el=>el.clientWidth>0);
          const overflow=[...document.querySelectorAll('html,article,.content,.files,.key,footer,header,.check')]
                         .filter(el=>el.scrollWidth>el.clientWidth+1);
          return [images.length,images.every(el=>el.naturalWidth===1440&&el.naturalHeight===540),
                  images.every(el=>el.classList.contains('arrow')),overflow.length];
        });
        assert.deepEqual(result,[2,true,marker==='arrow',0]);
      }
      if(width===1440&&process.env.KIT_CAPTURE){
        await p.evaluate(()=>scrollTo(0,0));
        await p.screenshot({path:process.env.KIT_CAPTURE});
      }
    }
    await p.focus('#arrow');
    await p.keyboard.press('ArrowRight');
    assert(await p.locator('#car').isChecked());
    for(const item of await p.locator('details summary').all())await item.click();
    assert.equal(await p.locator('details[open]').count(),2);
    assert.deepEqual(errors,[]);
    console.log('PASS parked guide, six widths, both keyboard and pointer, local links, live APK and one NBT');
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
