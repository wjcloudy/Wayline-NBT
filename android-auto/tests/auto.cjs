// Auto companion contract. The only injected readings are fixture data.
// Optional PNGs use production components with local assets, never HTTP.
const {chromium}=require(process.env.PW||'playwright');
const assert=require('node:assert/strict'),fs=require('node:fs');
const {pathToFileURL}=require('node:url');
const path=require('node:path');
const file=pathToFileURL(path.join(__dirname,'../app/src/main/assets/index.html')).href;
const out=path.join(__dirname,'../app/build/auto-checks');
(async()=>{
 fs.mkdirSync(out,{recursive:true});
 const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:{})});
 try{
  const p=await browser.newPage({colorScheme:'light',locale:'en-GB'});
  const errors=[];
  p.on('pageerror',e=>{errors.push(e.message);console.log(e.stack)});
  p.setDefaultTimeout(4500);
  await p.route(/^https?:/,r=>r.abort());
  await p.addInitScript(()=>{
    window.trips=[];window.opened=0;
    window.Phone={
      shared:()=>'',resumeTrip:()=>'',state:()=>'',projection:()=>3,canFloat:()=>false,
      hasTrafficKey:()=>false,learnedEfficiency:()=>'[0,0]',projectedProfile:x=>window.saved=JSON.parse(x),
      carPaired:()=>true,carReadings:()=>true,phoneMap:()=>'UK · 27 Dec 2026',nbtMaps:()=>window.mapsOpened=true,nbtStatus:()=>'Paired',huStatus:()=>'Live iDrive · SME',huDashboard:()=>JSON.stringify({soc:67.3,rangeKm:156,outside:8}),nbtLink:()=>window.opened++,
      begin:t=>window.trips.push(JSON.parse(t)),voicePlace:()=>{},
      search:q=>receive('places',JSON.stringify([{name:'Oxford station',lat:51.752,lon:-1.2577}]))
    };
  });
  for(const [width,height] of [[320,620],[360,740],[412,920],[820,395]]){
    await p.setViewportSize({width,height});await p.goto(file);await p.waitForSelector('#voicePlace');
    const turn=await p.evaluate(()=>{
      const yaw=new MapHeading(),car=new MapHeading(),side=100/METRES_PER_MILE;
      const line=[[0,51,0],[0,51.0009,side],[.00143,51.0009,2*side]];
      let last=0,largest=0,offset=0;
      for(let f=0;f<210;f++){
        const at=(55+f/2)/METRES_PER_MILE,dt=f===0?null:1/30;
        const marker=roadHeading(line,at,15),view=roadHeading(line,at,15,true);
        const next=yaw.update(marker+.72*Math.max(-.76,Math.min(.76,angleDelta(view,marker))),dt,true);
        offset=Math.max(offset,Math.abs(angleDelta(car.update(marker,dt,false),next)));
        largest=Math.max(largest,Math.abs(angleDelta(next,last)));last=next;
      }
      yaw.update(-.02,null,true);
      const wrap=yaw.update(Math.PI*2+.02,.033,true);
      return {largest,offset,last,wrap};
    });
    assert(turn.largest>0&&turn.largest<.046&&turn.offset>.05&&turn.offset<.9);
    assert(Math.abs(turn.last-Math.PI/2)<.002&&Math.abs(turn.wrap)<.024);
    assert.equal(await p.locator('#ownChoice').getAttribute('aria-pressed'),'true');
    assert.equal(await p.evaluate(()=>document.documentElement.classList.contains('night')),true);
    assert.equal(await p.locator('#carFeed').count(),1);
    assert.equal(await p.locator('#carFeed').innerText(),'Live');
    assert.match(await p.locator('#carReading').innerText(),/67.3%/);
    assert.equal(await p.locator('#soc').isVisible(),false);
    assert.doesNotMatch(await p.innerText('article'),/Bluetooth|OBD|dongle|adapter/i);
    assert.deepEqual(await p.evaluate(()=>{
      const stop={arrival:62.8,target:45,minutes:0,safe:true};
      return [visitLevel(stop,true),leaveLevel(stop),visitLevel({...stop,target:80,minutes:12},true),
        visitLevel({...stop,safe:false}),visitLevel({...stop,arrival:null}),visitLevel({...stop,arrival:45})];
    }),['62% · No charge needed','62%','62% → 80% · 12 min','62% · Check next leg','—','45% · No charge needed']);
    assert.equal(await p.locator('#phoneMap').innerText(),'UK · 27 Dec 2026');
    assert.match(await p.innerText('#transferHint'),/Send to iDrive/);
    assert.equal(await p.locator('#startNav').isVisible(),false);
    assert(await p.locator('#openOffline').evaluate(el=>el.getBoundingClientRect().bottom<innerHeight||innerHeight<440));
    assert.equal(await p.locator('#pairNote').isVisible(),false);
    assert.equal(await p.innerText('#rangeNumber'),'97');
    assert.equal(await p.innerText('#airNumber'),'8 °C');
    if(width===412){
      await p.evaluate(async()=>{await document.fonts.ready;await document.getElementById('phoneCar').decode()});
      await p.screenshot({path:path.join(out,'phone.png')});
    }
    await p.evaluate(()=>{
      window.good=Phone.huDashboard;Phone.huDashboard=()=>JSON.stringify({soc:30,rangeKm:179,outside:-12.5});
      checkParkedCharge();
    });
    assert.equal(await p.getAttribute('#carStats','data-level'),'reserve');
    assert.equal(await p.innerText('#rangeNumber'),'111');
    if(height>500)assert(await p.evaluate(()=>{
      const rect=id=>document.getElementById(id).getBoundingClientRect();
      // The outer tenth of this transparent render contains no bodywork.
      return rect('phoneCar').right-rect('phoneCar').width*.09+8<rect('carReading').left;
    }));
    await p.evaluate(()=>{Phone.huDashboard=()=>JSON.stringify({soc:10});checkParkedCharge()});
    assert.equal(await p.getAttribute('#carStats','data-level'),'low');
    assert.equal(await p.innerText('#airNumber'),'');
    assert.equal(await p.innerText('#rangeNumber'),'');
    await p.evaluate(()=>{Phone.huDashboard=()=>'';checkParkedCharge()});
    assert.equal(await p.innerText('#levelNumber'),'');
    assert.equal(await p.innerText('#carFeed'),'Waiting');
    await p.evaluate(()=>{Phone.huDashboard=window.good;checkParkedCharge()});
    await p.click('#openOffline');
    assert.equal(await p.evaluate(()=>window.mapsOpened),true);
    await p.evaluate(()=>{Phone.sendsTrips=()=>true;checkParkedCharge()});
    assert.match(await p.innerText('#transferHint'),/automatically/);
    await p.evaluate(()=>{
      const bands=Array.from({length:12},(_,i)=>[20+10*i,1,1,1.05,14+.01*i*i,[0,2,9,48,89,189,240,75,82,133,23,0][i]]);
      const groups=Array.from({length:4},(_,i)=>({cells:[[10,3],[24,3.1],[78,3.4],[96,3.9],[112,4],[22,4.1],[9,3.9],[1]],delta:-.15,shift:.06}));
      window.Phone.learnedEfficiency=()=>JSON.stringify([1,528,bands,0,false,{groups,total:400,group:1,current:-1}]);
      preferencePage('trimPrefs');
    });
    assert.equal(await p.locator('.airStudy tbody tr').count(),8);
    assert.equal(await p.locator('.airStudy [data-air]').count(),4);
    assert.match(await p.locator('.airPlot').innerText(),/Saved data only/);
    assert.equal(await p.locator('.effGraph .sampleMark').count(),13);
    await p.click('[data-air="3"]');
    assert.equal(await p.getAttribute('[data-air="3"]','aria-pressed'),'true');
    assert.equal(await p.locator('#trimPrefs').evaluate(x=>x.scrollWidth<=x.clientWidth+1),true);
    if(width===412){
      // Keep the preview uncropped even when the real phone scrolls.
      await p.setViewportSize({width,height:1440});
      await p.locator('.airStudy').screenshot({path:path.join(out,'air-study.png')});
      await p.setViewportSize({width,height});
    }
    const live=await p.evaluate(()=>{
      const v=carEfficiency();v.airModel.current=2;
      return airLearning({...v,active:true,live:true,valid:true,positionFresh:true,outsideTemp:8},true);
    });
    assert.match(live,/8.0 °C outside/);assert.match(live,/-15.0%/);assert.match(live,/\+6.0%/);
    await p.evaluate(()=>leavePreferences(true));
    await p.click('#openHeadUnit');assert.equal(await p.evaluate(()=>window.opened),1);
    await p.fill('#query','Oxford');await p.click('#find [aria-label="Find destination"]');
    await p.waitForSelector('#changePlace');await p.click('#startNav');
    const trip=await p.evaluate(()=>trips[0]);
    assert.ok(trip);assert.equal(trip.headUnit,true);assert.equal(trip.maps,false);
    assert.equal(trip.review,true);assert.equal(trip.name,'Oxford station');
    for(const bad of ['adapter','transport','soc'])assert.equal(bad in trip,false);
    assert.equal(await p.evaluate(()=>'soc' in saved),false);
    await p.evaluate(()=>{
      const reading={kw:41.096,amps:111.3,volts:369.24,deltaMv:15,outsideTemp:8};
      const samples=[[0,3.2],[60000,33],[120000,39],[180000,43.2],[240000,43.5],[300000,43.8],[360000,42.5],[420000,41.096]];
      const thermal={points:[[0,16.3],[60000,16.7],[120000,17.5],[180000,18],[240000,18.6],[300000,19],[360000,19.5],[420000,20.2]]};
      openSheet('test-graph','Charging',batteryPowerCard(reading,67.3,samples,{min:19.3,avg:20.2,max:21.2},thermal));
    });
    const card=p.locator('.packPower');
    assert.match(await card.innerText(),/15 mV/);assert.match(await card.innerText(),/8.0 °C/);
    assert.match(await card.innerText(),/20.2 °C/);assert.match(await card.innerText(),/41.1/);
    assert.equal(await card.locator('.powerGraph svg[role=img]').count(),1);
    assert.equal(await card.locator('g.tempLine').count(),1);
    assert.equal(await card.evaluate(c=>c.scrollWidth<=c.clientWidth+1),true);
    if(width===412)await card.screenshot({path:path.join(out,'charge-card.png')});
    const unknown=await p.evaluate(()=>batteryPowerCard(null,undefined,[],null,null,{}));
    assert.doesNotMatch(unknown,/Live iDrive|41\.1|67\.3|mV|Outside/);assert.match(unknown,/No fresh reading/);
    await p.evaluate(()=>{
      window.packet={...demo(),tripId:trips[0].tripId,headUnit:true,batteryKnown:true,live:true,
        soc:65.7,speed:0,source:'iDrive',status:'Test',speedFresh:true,review:false,plot:[],stops:[]};
      Phone.state=()=>JSON.stringify(packet);sync();tripMenu();
    });
    assert.match(await p.innerText('#sheet'),/stays on your phone.*Android Auto decides/);
    await p.click('#tripBattery');
    assert.equal(await p.inputValue('#soc'),'65.7');
    await p.evaluate(()=>{Object.assign(packet,{batteryKnown:false,live:false,soc:null,source:'iDrive unavailable'});sync()});
    assert.equal(await p.inputValue('#soc'),'');
    assert(await p.isDisabled('#soc'));
    assert.equal(await p.isVisible('#sheet [data-charge]'),false);
    assert.doesNotMatch(await p.innerText('#sheet'),/adapter|OBD|dongle/i);
    await p.evaluate(()=>{Object.assign(packet,{batteryKnown:true,live:true,soc:0,source:'iDrive'});sync()});
    assert.equal(await p.inputValue('#soc'),'0.0');
    assert(await p.isDisabled('#soc'));
    assert(await p.isVisible('#sheet [data-charge]'));
    console.log('PASS',width,height,'dark planner, head-unit only, charge curve, cell spread and unavailable data');
  }
  assert.deepEqual(errors,[]);
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
