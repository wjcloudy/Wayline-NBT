// WebView UI contract. No account, network, speech service or vehicle needed.
const {chromium}=require(process.env.PW||'playwright');
const assert=require('node:assert/strict');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
const file=pathToFileURL(path.join(__dirname,'../app/src/main/assets/index.html')).href;
(async()=>{
 const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:{})});
 try{
  const p=await browser.newPage();
  const errors=[];
  p.on('pageerror',e=>{errors.push(e.message);console.log(e.stack)});
  p.setDefaultTimeout(5000);
  await p.route(/^https?:/,r=>r.abort());
  await p.addInitScript(()=>{
    window.sent=[];window.linkOpens=0;window.calls=0;
    window.Phone={
      shared:()=>'',resumeTrip:()=>'',state:()=>'',projection:()=>0,canFloat:()=>false,
      hasTrafficKey:()=>false,obdPaused:()=>false,learnedEfficiency:()=>'[0,0]',
      nbtStatus:()=>'<img src=x> Paired · manual transfer',nbtLink:()=>window.linkOpens++,
      voicePlace:()=>{window.calls++},
      search:q=>{window.sent.push(q);receive('places',JSON.stringify([{name:'Oxford',lat:51.752,lon:-1.2577}]))}
    };
  });
  for(const [width,height] of [[320,620],[360,740],[412,920],[820,395]]){
    await p.setViewportSize({width,height});
    await p.goto(file);
    await p.waitForSelector('#voicePlace');
    const dims=await p.evaluate(()=>{
      const rect=q=>document.querySelector(q).getBoundingClientRect();
      return [rect('#query').width,rect('#query').right,rect('#voicePlace').left,rect('#voicePlace').right,
         rect('#find [aria-label="Find destination"]').left,rect('#find [aria-label="Find destination"]').right,
         document.body.scrollWidth];
    });
    assert(dims[0]>70&&dims[1]<=dims[2]&&dims[3]<=dims[4]&&dims[5]<=width&&dims[6]<=width,JSON.stringify({width,dims}));
    await p.fill('#query','OX');
    await p.click('#voicePlace');
    assert.equal(await p.evaluate(()=>window.calls),1);
    await p.evaluate(()=>receive('speechError','Voice search unavailable. Type an address or postcode.'));
    assert.match(await p.innerText('#places'),/unavailable/);
    assert.equal(await p.inputValue('#query'),'OX');
    await p.click('#voicePlace');
    await p.evaluate(()=>receive('speechPlace','Oxford railway station'));
    assert.deepEqual(await p.evaluate(()=>window.sent),['Oxford railway station']);
    assert.match(await p.innerText('#places'),/Oxford/);
    await p.click('#settingsButton');
    const row=p.locator('[data-pref="nbtLink"]');
    await row.waitFor({state:'visible'});
    assert.equal(await row.locator('img').count(),0);
    assert.match(await row.innerText(),/BMW iDrive/);
    await row.click();
    assert.equal(await p.evaluate(()=>window.linkOpens),1);
    console.log('PASS',width,height,'voice, fallback, destination search and BMW settings');
  }
  assert.deepEqual(errors,[]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
