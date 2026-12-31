// WebView UI contract. No account, network, speech service or vehicle needed.
const {chromium}=require(process.env.PW||'playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
const file=pathToFileURL(path.join(__dirname,'../app/src/main/assets/index.html')).href;
const out=path.join(__dirname,'../app/build/auto-checks');
(async()=>{
 fs.mkdirSync(out,{recursive:true});
 const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:{})});
 try{
  const p=await browser.newPage({locale:'en-GB',timezoneId:'Europe/London'});
  await p.clock.setFixedTime(new Date('2026-12-20T12:00:00Z'));
  const errors=[];
  p.on('pageerror',e=>{errors.push(e.message);console.log(e.stack)});
  p.setDefaultTimeout(5000);
  await p.route(/^https?:/,r=>r.abort());
  await p.addInitScript(()=>{
    window.sent=[];window.linkOpens=0;window.calls=0;
    window.Phone={
      shared:()=>'',resumeTrip:()=>'',state:()=>'',projection:()=>0,canFloat:()=>false,
      hasTrafficKey:()=>false,learnedEfficiency:()=>'[0,0]',
      nbtMaps:()=>window.openedMaps=true,nbtStatus:()=>'<img src=x> Paired · manual transfer',nbtLink:()=>window.linkOpens++,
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
    assert.match(await p.innerText('#carFeed'),/Not paired/);
    assert.equal(await p.locator('#linkLabel').innerText(),'Pair Wayline');
    assert.equal(await p.locator('article').evaluate(e=>e.scrollWidth<=e.clientWidth+1),true);
    assert.equal(await p.locator('#phoneNavigator').innerText(),'Wayline');
    assert.equal(await p.locator('#mapsChoice').isVisible(),false);
    assert.match(await p.innerText('#pairNote'),/separately.*Manager/);
    if(width===412){
      await p.evaluate(()=>document.fonts.ready);
      assert(await p.locator('#phoneCar').evaluate(img=>img.complete&&img.naturalWidth>1000));
      assert.equal(await p.evaluate(()=>[...document.fonts].filter(f=>f.family==='Wayline'&&f.status==='loaded').length),3);
      await p.screenshot({path:path.join(out,'phone-start.png')});
    }
    await p.click('#navSettings');
    await p.click('#mapsChoice');
    await p.click('#prefBack'); // back discards the uncommitted change
    await p.click('#prefSave');
    assert.equal(await p.innerText('#phoneNavigator'),'Wayline');
    await p.click('#navSettings');
    await p.click('#mapsChoice');
    assert.equal(await p.locator('#mapsChoice svg:last-child').isVisible(),true);
    if(width===412)await p.screenshot({path:path.join(out,'phone-navigation.png')});
    await p.click('#prefSave');
    assert.equal(await p.innerText('#phoneNavigator'),'Google Maps');
    assert.equal(await p.evaluate(()=>linkOpens),0);
    await p.reload();
    await p.waitForSelector('#navSettings');
    assert.equal(await p.innerText('#phoneNavigator'),'Google Maps');
    await p.click('#navSettings');
    await p.click('#ownChoice');
    await p.click('#prefSave');
    await p.click('#settingsButton');
    const sections=await p.locator('#prefIndex [data-pref]').evaluateAll(els=>els.map(v=>v.dataset.pref).filter(x=>!x.startsWith('nbt')));
    for(const id of sections){
      await p.click('[data-pref="'+id+'"]');
      await p.waitForSelector('#'+id+':visible');
      assert(await p.locator('#preferences').evaluate(el=>el.scrollWidth<=el.clientWidth+1),id+' overflow at '+width);
      await p.click('#prefBack');
    }
    // Back cancels the draft. An invalid number must not trap the user
    // in Settings or leak to a different page on its next Save.
    await p.click('[data-pref="carOptions"]');
    const original=await p.inputValue('#reserve');
    await p.fill('#reserve','4');
    await p.click('#prefBack');
    await p.click('[data-pref="carOptions"]');
    assert.equal(await p.inputValue('#reserve'),original);
    await p.fill('#reserve','999');
    await p.evaluate(()=>back());
    assert.equal(await p.isVisible('#prefIndex'),true);
    assert.equal(await p.inputValue('#reserve'),original);
    await p.click('[data-pref="navPrefs"]');
    assert.match(await p.innerText('#navPrefs'),/stays on your phone.*Android Auto decides/);
    await p.selectOption('#unit','km');
    await p.click('#overlayChoice');
    await p.click('#prefBack');
    assert.equal(await p.inputValue('#unit'),'auto');
    assert.equal(await p.evaluate(()=>wantCard),false);
    await p.click('#prefSave');
    await p.evaluate(()=>showDestinations([
      {name:'Oxford Parkway, Oxfordshire',lat:51.8,lon:-1.28},{name:'Oxford station, Oxford',lat:51.75,lon:-1.27}]));
    await p.click('.match:nth-of-type(2)');
    assert.match(await p.innerText('#places'),/Oxford station/);
    await p.click('#changePlace');
    assert.equal(await p.locator('.match').count(),2);
    await p.evaluate(()=>clearDestination());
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
    if(width===412)await p.screenshot({path:path.join(out,'phone-plan.png')});
    await p.click('#settingsButton');
    const row=p.locator('[data-pref="nbtLink"]');
    await row.waitFor({state:'visible'});
    assert.equal(await row.locator('img').count(),0);
    assert.match(await row.innerText(),/BMW iDrive/);
    if(width===412)await p.screenshot({path:path.join(out,'phone-options.png')});
    await row.click();
    assert.equal(await p.evaluate(()=>window.linkOpens),1);
    if(width===412){
      await p.click('#prefSave');await p.click('#close');
      await p.waitForFunction(()=>camera?.tracking&&!camera.flying&&camera.scale>2500000);
      await p.evaluate(()=>document.fonts.ready);
      assert.match(await p.innerText('#directions'),/Demo/);
      await p.screenshot({path:path.join(out,'phone-journey.png')});
      await p.click('#more');
      assert.match(await p.innerText('#sheet'),/Simulated sites/);
      await p.screenshot({path:path.join(out,'phone-chargers.png')});
    }
    console.log('PASS',width,height,'9 settings pages, navigation default, cancel, voice, typed fallback, multiple results and pairing');
  }
  assert.deepEqual(errors,[]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
