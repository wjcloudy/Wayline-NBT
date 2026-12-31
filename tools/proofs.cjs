// Builds self-contained review sheets from the actual X11 and Android test output.
// The Android Auto pane's layout is illustrative. Only a host can draw its chrome.
const fs = require('fs'), path = require('path')
const {chromium} = require(process.env.PW || 'playwright')
const version = fs.readFileSync('Makefile','utf8').match(/^VER := (\d+\.\d+\.\d+)\b/m)[1]
const target = process.env.WAYLINE_OUTPUT || 'output/wayline-drive'
const nbt = process.env.WAYLINE_PREVIEWS || 'build/cockpit/captures'
const aa = 'android-auto/app/build/auto-checks'
const file = (root,name) => path.join(root,name)
const source = (root, name) => 'data:image/png;base64,'+fs.readFileSync(file(root,name+'.png')).toString('base64')
const esc=s=>s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;')
fs.mkdirSync(target,{recursive:true})
async function shot(b, name, w,h, css,content) {
    const p = await b.newPage({viewport:{width:w,height:h}})
    try{
        await p.setContent('<!doctype html><html lang=en><meta charset=utf-8><style>*{box-sizing:border-box;margin:0}body{background:#07121e;color:#f4f8fc;font-family:Roboto,Segoe UI,Arial,sans-serif}img{display:block}'+css+'</style>'+content+'</html>')
        await p.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
        const bad = await p.evaluate(()=>[...document.querySelectorAll('header,article,b,span,main,body')].filter(n=>
            n.scrollWidth>n.clientWidth+1||n.scrollHeight>n.clientHeight+1).map(n=>n.tagName+' '+n.scrollWidth+'×'+n.scrollHeight))
        if(bad.length)throw Error('Overflow in '+name+' '+bad)
        await p.screenshot({path:file(target,name+'.png')})
    }finally{await p.close()}
}
async function host(b) {
    for(const name of ['live','shared','wait']){
        const pane=JSON.parse(fs.readFileSync(file(aa,name+'-pane.json'),'utf8'))
        for(const w of [1440,960]){
            const small=w===960
            await shot(b,'auto-'+name+'-'+w,w,540,`
            body{background:#181b1f;height:540px;padding:0 ${small?28:48}px;color:#f3f5f6}
            header{display:flex;align-items:center;gap:32px;height:83px;font-weight:500;font-size:34px;border-bottom:1px solid #3a3d41}
            main{display:flex;align-items:center;justify-content:space-between;height:457px}
            section{flex:1}article{height:107px;display:flex;flex-direction:column;justify-content:center;gap:5px;white-space:nowrap}
            article+article{border-top:1px solid #383b40}
            b,span{display:block}b{font-size:${small?27:30}px;font-weight:550}
            span{font-size:${small?23:27}px;color:#c5c9d0}
            footer{display:flex;gap:22px;align-items:center;height:103px}
            strong{font-size:${small?24:28}px;color:#d6e2f4;font-weight:500;background:#343940;padding:14px ${small?28:37}px;border-radius:60px}
            strong:first-child{background:#adcaff;color:#0a284c}
            aside{width:${small?338:536}px;display:grid;place-items:center}
            aside img{width:${small?330:405}px}
            header em{margin-left:auto;font-size:26px;font-style:normal;color:#a8cbff}`,
            '<header>'+esc(pane.title)+'<em>'+esc(pane.nav)+'</em></header><main><section>'+
            pane.rows.map(r=>'<article><b>'+esc(r[0])+'</b><span>'+esc(r[1])+'</span></article>').join('')+
            '<footer>'+pane.actions.map(a=>'<strong>'+esc(a)+'</strong>').join('')+'</footer></section><aside><img src="'+source(aa,name+'-pane')+'"></aside></main>')
        }
    }
    await shot(b,'auto-widget-1440',1440,540,'body{background:#090e16;display:flex;align-items:center;gap:24px}img+img{width:432px;height:510px;object-fit:contain}',
        '<img src="'+source(aa,'navigation-960')+'"><img src="'+source(aa,'panel-drive-432')+'">')
}
const junctions=[
    ['left-three','Turn left'],['right-four','Turn right'],['straight-right','Keep ahead'],['uturn','U-turn'],
    ['slight-left','Bear left'],['slight-right','Bear right'],['sharp-left','Sharp left'],['sharp-right','Sharp right'],
    ['multi','All lanes'],['choice','Either left lane'],['split','Bear left at fork'],['unmarked','No direction data'],
    ['five','Five lanes'],['six','Six lanes'],['seven','Seven lanes'],['straight-eight','Eight lanes'],
    ...[0,1,2,3,4,5,6,12].map(n=>['round-'+n,n?'Exit '+n:'Unnumbered'])
]
async function lanes(b){
    const all=junctions.map(([id,t])=>({id,t,full:source(nbt,'full-'+id),split:source(nbt,'split-'+id)}))
    const hero='<header><h1>Wayline &nbsp; / &nbsp; Lane guidance</h1><p>24 simulated junctions &nbsp; · &nbsp; 1440 × 540 and 960 × 540 &nbsp; · &nbsp; Native NBT renderer</p></header>'
    const html='<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width"><title>Wayline lane guidance</title><style>body{background:#030c17;color:#edfbff;font:18px/1.5 Segoe UI,Arial,sans-serif;max-width:1460px;margin:24px auto;padding:0 18px}header,h2{font-weight:600}h1{font-size:1.72em;margin:0}p{color:#99cceb;margin:4px 0 18px}section{border-top:1px solid #254053;margin-top:30px}figure{margin:8px 0 24px}figcaption{color:#b8dcf1;font-size:16px;padding:6px 0}img{max-width:100%;display:block;background:#071524}</style>'+hero+
    '<p>These are test inputs on a replay route. Green marks recommended lanes. The exit number comes from the route. It does not specify a road angle.</p>'+
    all.map(({t,full,split},i)=>'<section><h2>'+String(i+1).padStart(2,'0')+' &nbsp; '+(i>=16?'Roundabout &nbsp; / &nbsp; ':'')+t+'</h2><figure><figcaption>Full display</figcaption><img alt="'+t+' full display" loading=lazy src="'+full+'"></figure><figure><figcaption>Left two thirds</figcaption><img alt="'+t+' split display" loading=lazy src="'+split+'"></figure></section>').join('')+'</html>'
    fs.writeFileSync(file(target,'lane-review.html'),html)
    for(const mode of ['full','split']){
        const compact=mode==='split'
        const panel=(img,cls,x,y,w,h,scale)=>'<div class="'+cls+'" style="width:'+Math.floor(w*scale)+'px;height:'+Math.floor(h*scale)+'px"><img style="transform-origin:0 0;transform:scale('+scale+') translate(-'+x+'px,-'+y+'px)" src="'+img+'"></div>'
        const rail=r=>compact?panel(r[mode],'lanes',612,136,348,218,.84):panel(r[mode],'lanes',890,156,464,290,.63)
        await shot(b,'lanes-'+mode,1280,1260,`
        body{height:1260px;padding:20px 32px;background:#040f1b}
        header{height:58px;color:#deefff;font-weight:550;font-size:27px;display:flex;justify-content:space-between;align-items:center}
        small{font-size:19px;color:#8fc9ed;font-weight:400}
        section{display:grid;grid-template-columns:repeat(4,292px);gap:10px 16px;align-content:start}
        figure{background:#091826;border:1px solid #1a354b;border-radius:12px;overflow:hidden}
        figcaption{height:37px;padding:5px 14px;color:#dff4fa;font-size:19px}
        figure>div{overflow:hidden;position:relative}
        img{position:absolute}
        .lanes{margin:0 auto}
        .sign{margin:4px auto}
        .ring{display:flex;justify-content:space-between;align-items:center;padding:4px 0 4px 6px;}
        .ring .sign{margin:0}
        .ring .mini{margin:0}
        `,'<header>Lane guidance<small>Native replay &nbsp; / &nbsp; '+(compact?'Split &nbsp; 960':'Full &nbsp; 1440')+' × 540</small></header><section>'+
        all.slice(0,16).map(r=>'<figure><figcaption>'+r.t+'</figcaption>'+rail(r)+'</figure>').join('')+
        '</section><header>Roundabouts<small>UK clockwise travel &nbsp; / &nbsp; Follow the numbered exit</small></header><section>'+
        all.slice(16).map(r=>'<figure class=ring>'+(compact?panel(r[mode],'sign',6,85,372,99,.52):panel(r[mode],'sign',15,87,496,129,.39))+
            (compact?panel(r[mode],'mini',652,136,268,219,.34):panel(r[mode],'mini',944,156,357,291,.255))+'</figure>').join('')+'</section>')
    }
}
const pages = [
    ['Using the controller', [
        ['wide-picker','All pages','Turn to browse, press to open'],
        ['wide-tabs','Top menu','Jog up, then turn'],
        ['wide-choose-3d','Page actions','Turn on an instrument page'],
        ['wide-held-guide','Control guide','Hold OPTION'],
        ['wide-minimise','Return to iDrive','MENU from All pages'],
        ['wide-spoken-turns','Spoken turns','English audio for native routes']
    ]],
    ['Car and Drive', [
        ['vehicle-bridge','Vehicle','Range, charge and cabin'],
        ['drive-wide-config-A4','Instruments','Down from Drive to compare'],
        ['wheels-bridge','Tyres','Pressure and temperature'],
        ['cabin-bridge','Cabin','Seat heat and temperature'],
        ['doors-bridge','Doors and boot','Opening status'],
        ['wide-skate','Battery cutaway','Energy flow']
    ]],
    ['Drive · instruments and map', [
        ['drive-wide-A1','A1 Road','Default instruments'],
        ['drive-wide-M1','M1 Map','Guidance with live instruments'],
        ['drive-wide-A4','A4 Panorama','Optional wide power history'],
        ['motor-bridge','Regeneration','Torque, cells and tyres'],
        ['drive-live-M1','Free drive','Position on the offline map'],
        ['drive-wide-no-data','Unavailable readings','Dashes mark missing data']
    ]],
    ['Navigation', [
        ['wide-lane','Journey','3D map and suggested lanes'],
        ['overview','Overview','Route and arrival'],
        ['full-round-3','Roundabouts','Exit number and approach'],
        ['keyboard','Places','Rotary postcode entry'],
        ['nearby','Chargers','Nearby CCS sites'],
        ['route-preview','Route preview','From the phone']
    ]],
    ['Finding a route', [
        ['wide-free-gles','Free drive','BMW position without a route'],
        ['wide-native-bmw-pin','BMW destination','Use the destination pin'],
        ['wide-native-preview','Offline preview','Roads stored on the car'],
        ['wide-native-guidance','Offline guidance','Direct to a charger'],
        ['dial-traffic','Phone guidance','Simulated delay ahead'],
        ['wide-native-pack','Map files','Map, roads and route source']
    ]],
    ['Battery and energy', [
        ['battery','Battery','Pack power and cells'],
        ['charging','Charging','Charge rate and temperature'],
        ['plan','Energy plan','Reserve after charging'],
        ['wide-cells','Pack temperature','Compare at the same speed'],
        ['wide-curves','Curves','Compare outside conditions'],
        ['session-bridge','Charge session','Energy and battery health']
    ]],
    ['Learning and diagnostics', [
        ['wide-contours','Efficiency','Speed and outside air'],
        ['wide-surface','3D surface','Efficiency by condition'],
        ['wide-coverage','Training','Distance sampled'],
        ['power-health','Power updates','Read interval and interruptions'],
        ['data-status','Data status','Freshness and tyre coverage'],
        ['diag-codes','Diagnostics','Read-only fault details']
    ]],
    ['Connections and settings', [
        ['wide-phone','Phone link','Wayline Auto setup'],
        ['music-bridge','Music','YouTube Music controls'],
        ['map-marker','Settings','Arrow or BMW i3'],
        ['auto-on','Car readings','Automatic after permissions'],
        ['learning-on','Learn and save','Store local measurements'],
        ['send-data','Send car data','Separate phone permission']
    ]]
]
// Keep the printable guide and the mobile version tied to current captures.
async function controls(b){
    const version=fs.readFileSync('Makefile','utf8').match(/^VER := ([^\s]+)$/m)[1]
    const meter=fs.existsSync(file(nbt,'drive-feed-paired.png'))?'drive-feed-paired':'power-health'
    if(meter==='drive-feed-paired')fs.copyFileSync(file(nbt,meter+'.png'), file(target,'Power-rate.png'))
    const cards=[
        ['wide-tabs','↑','Top menu','Jog up from a page. Turn to highlight a tab and press to open it.',
         'Jog down to return without changing pages.'],
        ['wide-picker','MENU','All pages','Press MENU or turn left past Car on the top row. Turn through the list and press to open.',
         'Jog right to jump groups. MENU here minimises to Manager.'],
        ['drive-wide-config-A4','↓','Drive instruments','Jog down in Drive. Press, turn to A1 Road or A4 Panorama and press to save. BACK returns.',
         'Jog right for Map. Turn to zoom there or to change history on the instruments. Press for Trip.'],
        [meter,'OPTION','Live readings','From Drive open Power updates. Press, turn to Live and press again to save.',
         'Check both rates. CDS is BMW speed. CDS + cluster adds a second read when moving.'],
        ['wide-choose-3d','TURN','Page actions','Turn on Vehicle to reveal its actions. Press to select. On the map, turn to zoom.',
         'On Efficiency, turn for outside air. Jog down to switch to speed. Press for the next chart.'],
        ['nearby','NAV','Find a charger','Choose Nearby chargers, turn to a site and press Navigate. Distances in the list are straight-line.',
         'Other places show a preview. BACK cancels. NAV → End guidance clears the route.']
    ]
    const rows=cards.map(([id,key,label,body,help],index)=>
        '<section><img src="'+source(nbt,id)+'" width="1440" height="540" alt="'+esc(label)+' on the simulator">'+
        '<article><div class="num"><small>0'+(index+1)+'</small><kbd>'+esc(key)+'</kbd></div><h2>'+esc(label)+
        '</h2><p>'+esc(body)+'</p><p class="more">'+esc(help)+'</p></article></section>').join('')
    const html=`<!doctype html><html lang="en-GB"><head><meta name="viewport" content="width=device-width,initial-scale=1"><meta charset="UTF-8"><title>iDrive controller quick reference</title><style>*{box-sizing:border-box;margin:0}
html{color-scheme:dark;background:#03101d}
body{font:26px/1.38 "Segoe UI",Arial,sans-serif;color:#f5f9ff;background:radial-gradient(ellipse 95% 450px at 73% -110px,#134773 0%,transparent 76%),linear-gradient(#041425,#040e1c);max-width:1440px;margin:0 auto;padding:49px 56px 37px}
header,aside,aside div,section,.num{display:flex;align-items:center}
header,aside,.num{justify-content:space-between}
h1{font-weight:560;font-size:64px;letter-spacing:-2px;margin:2px 0 23px;line-height:1.2}
.eyebrow,small,.vers,footer div{font-size:21px;letter-spacing:2px;color:#76d6ff;font-weight:600}
.vers{font-size:26px;color:#b9dbfa;font-weight:400;margin-top:12px}
aside{padding:21px 26px;border-radius:12px;border:1px solid #345a80;background:linear-gradient(170deg,#17416a77,#081b3399);margin-bottom:6px}
aside div{gap:14px}
aside span{color:#c1d5e9}
aside b{font-weight:500;margin-left:9px}
kbd{display:inline-flex;align-items:center;justify-content:center;height:42px;min-width:52px;padding:0 13px 2px;color:#d6f1ff;background:linear-gradient(#1e4468,#061629 62%,#092547);box-shadow:inset 0 1px #9bd6ffc7,0 1px 9px #0007;border:1px solid #356d9c;border-radius:9px;font:600 21px "Segoe UI",Arial,sans-serif;letter-spacing:.8px}
section{padding:33px 0;gap:44px;border-bottom:1px solid #234057}
img{width:60%;height:auto;border-radius:9px;border:1px solid #294460;box-shadow:0 8px 20px #0004;display:block}
article{flex:1;min-width:0}
.num{justify-content:flex-start;gap:20px}
.num kbd{font-size:19px;height:35px;min-width:46px}
small{font-variant-numeric:tabular-nums;font-weight:450}
h2{font-size:38px;letter-spacing:-.5px;font-weight:550;line-height:1.22;margin:8px 0 11px}
p{font-size:25px;line-height:1.34;color:#e0edf8}
p.more{font-size:23px;color:#a8c3dc;margin-top:12px}
footer{padding-top:28px}
footer b{font-weight:520;color:#7dd5ff;font-size:27px}
footer p{margin-top:6px;font-size:23px;color:#c5d9e8}
footer strong{color:#f5fbff;font-weight:560}
footer div{color:#87a4bd;font-size:18px;letter-spacing:0;font-weight:400;padding-top:20px}
@media(max-width:1100px){body{padding:26px 24px;font-size:20px}
h1{font-size:40px;letter-spacing:-1px}
aside{padding:16px;gap:14px;flex-wrap:wrap}
aside div{gap:8px}
kbd{font-size:16px;height:32px}
section{gap:23px}
p,footer p{font-size:20px}
p.more{font-size:18px}
h2{font-size:28px}
.eyebrow,.vers{font-size:16px}}
@media(max-width:850px){body{font-size:16px;padding:26px 16px}
section{flex-direction:column;align-items:flex-start;gap:17px;padding:23px 0}
img{width:100%}
h1{font-size:32px}
.vers{display:none}
aside{padding:13px}
aside div{gap:5px;flex-wrap:wrap}
aside b{margin-left:5px}
kbd,.num kbd{padding:0 7px;font-size:14px;height:29px;min-width:32px}
h2{display:inline;font-size:24px}
p,footer p{font-size:17px;margin-top:8px}
p.more{font-size:16px;margin-top:8px}
.num{display:inline-flex;gap:8px;margin-right:14px;vertical-align:3px}
small{font-size:16px}
footer div{font-size:14px}
footer b{font-size:20px}}
</style></head><body><header><div><span class="eyebrow">BMW i3 &nbsp; / &nbsp; NBT EVO</span><h1>Using the iDrive controller</h1></div><b class="vers">${esc(version)}
</b></header><aside><div><kbd>←</kbd><span>or</span><kbd>BACK</kbd><b>Go up one level</b></div><div><span>Hold</span><kbd>OPTION</kbd><b>Control guide</b></div></aside>
${rows}<footer><b>Route source &nbsp; / &nbsp; auto</b><p>For phone routing, start <strong>iDrive navigation</strong> on the paired phone. For offline directions, import <strong>uk.wlg</strong> in Manager Files. Both need a fresh BMW GPS fix.</p><div>Parked test &nbsp; · &nbsp; Simulator examples &nbsp; · &nbsp; Map data © OpenStreetMap contributors</div></footer></body></html>`
    fs.writeFileSync(file(target,'iDrive-controls.html'),html)
    const p=await b.newPage()
    try{
        await p.setContent(html)
        await p.evaluate(()=>Promise.all([...document.images].map(i=>i.decode())))
        for(const width of [320,390,820,960,1440]){
            await p.setViewportSize({width,height:820})
            const ok=await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth &&
                Array.from(document.images).every(i=>i.naturalWidth===1440&&i.naturalHeight===540))
            if(!ok)throw Error('Check control guide at '+width)
        }
        await p.screenshot({path:file(target,'iDrive-controls.png'),fullPage:true})
    }finally{await p.close()}
}
async function contact(b){
    let no=0
    const sections=pages.map(([name,rows])=>'<section><h2>'+esc(name)+'</h2><main>'+rows.map(([id,title,caption])=>{
        const mark=String(++no).padStart(2,'0')
        const png=fs.readFileSync(file(nbt,id+'.png'))
        if(png.readUInt32BE(16)!==1440||png.readUInt32BE(20)!==540)throw Error('Wrong source size '+id)
        return '<figure id="screen-'+mark+'"><figcaption><i>'+mark+'</i><b>'+esc(title)+'</b><span>'+esc(caption)+'</span></figcaption>'+
            '<a href="#screen-'+mark+'"><img alt="'+esc(title)+'" width="1440" height="540" src="data:image/png;base64,'+png.toString('base64')+'"></a>'+
            '<a class="back" href="#row-'+mark+'">Close</a><div id="row-'+mark+'"></div></figure>'
    }).join('')+'</main></section>').join('')
    const html='<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Wayline for BMW i3 · NBT EVO</title><style>'+
        `*{box-sizing:border-box;margin:0}body{font-family:"Segoe UI",sans-serif;background:radial-gradient(ellipse 88% 480px at 18% 0,#0d3460,transparent),#040e1d;color:#ebf6ff;padding:46px 52px 32px;max-width:3000px;margin:0 auto}
        header,footer,figcaption,h2{display:flex;align-items:center}
        header,footer{justify-content:space-between;gap:24px}
        header{border-bottom:1px solid #385470;padding-bottom:30px}
        header p{font-size:25px;color:#afd5ff;line-height:1.55;text-align:right}
        h1{font-size:67px;letter-spacing:-.035em;font-weight:550}
        h1 em{font-weight:350;font-style:normal;color:#9dc9ea;margin-left:22px}
        h2{font-size:33px;letter-spacing:-.02em;gap:15px;font-weight:540;color:#ddf3ff;margin:28px 0 12px}
        h2:before{content:'';width:5px;height:29px;border-radius:3px;background:linear-gradient(#99f7ff,#207dff);box-shadow:0 0 18px #2797ff80}
        main{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:18px 25px}
        figure{position:relative;break-inside:avoid;min-width:0}
        figcaption{height:51px;line-height:1.1;gap:14px;padding:0 2px}
        b{font-size:25px;font-weight:550}i{color:#78d8ff;font-style:normal;font-weight:500;font-size:18px;font-variant-numeric:tabular-nums}
        span{color:#a1b8d0;margin-left:auto;font-size:21px}
        img{display:block;width:100%;height:auto;border-radius:11px;box-shadow:0 0 0 1px #284762}
        a{color:#b8edff}a:focus-visible{outline:3px solid #61c3ff}
        footer{font-size:21px;border-top:1px solid #2c4258;padding-top:22px;margin-top:36px;color:#9bbad0}
        .back{display:none}figure:target{position:fixed;inset:0;z-index:3;background:#020c19f7;display:grid;place-content:center;padding:2vw}
        figure:target img{width:min(96vw,1920px,216vh)}
        figure:target .back{display:block;text-align:center;font-size:22px;line-height:2.5}
        figure>div{position:absolute;left:0;top:-120px}
        @media(max-width:1920px){main{grid-template-columns:repeat(2,minmax(0,1fr))}span{font-size:16px}b{font-size:20px}}
        @media(max-width:1200px){body{padding:18px}main{grid-template-columns:1fr}h1{font-size:34px}h1 em{margin-left:8px}h2{font-size:24px}header p,footer{font-size:15px}header,footer{flex-wrap:wrap;gap:8px}header p{text-align:left}}
        @media(max-width:560px){span{display:none}b{font-size:17px}figcaption{height:38px}}
        @media print{section{break-after:page}body{padding:0}main{grid-template-columns:1fr 1fr}figcaption span{display:none}}
        `+'</style><body><header><h1>Wayline<em>BMW i3</em></h1><p>NBT EVO &nbsp; / &nbsp; '+version+'<br>'+no+' screens &nbsp; · &nbsp; 1440 × 540</p></header>'+
        sections+'<footer>Native desktop simulator &nbsp; · &nbsp; Example journeys and vehicle readings<span>Map data © OpenStreetMap contributors</span></footer></body></html>'
    fs.writeFileSync(file(target,'Wayline-NBT.html'),html)
    const p=await b.newPage({viewport:{width:2304,height:1100}})
    try{
        await p.setContent(html);await p.evaluate(()=>Promise.all(Array.from(document.images,i=>i.decode())))
        const fail=await p.evaluate(()=>Array.from(document.querySelectorAll('figcaption')).filter(e=>e.scrollWidth>e.clientWidth||e.offsetHeight>51||e.lastChild.clientHeight>30).map(e=>e.innerText))
        if(fail.length)throw Error('Bad caption '+fail)
        await p.screenshot({path:file(target,'Wayline-NBT.png'),fullPage:true})
        await p.setViewportSize({width:390,height:840})
        await p.locator('figure a').first().click()
        if(!await p.locator('figure:target .back').isVisible())throw Error('Missing large preview')
        await p.locator('figure:target .back').click()
        if(await p.evaluate(()=>document.documentElement.scrollWidth>390))throw Error('Contact sheet clips on phones')
        if(await p.locator('figure').count()!==no)throw Error('Missing native screen')
        console.log('PASS '+no+' native screens, 1440 × 540, desktop and mobile gallery')
    }finally{await p.close()}
}
async function widgets(b){
    const choices=['A   /   Horizontal bar','B   /   Open arc','C   /   Vertical bar']
    const options=choices.map((name,i)=>'<section><h2>'+name+'</h2><img src="'+source(aa,'gauge-'+i+'-drive-432')+
        '"><img class="short" src="'+source(aa,'gauge-'+i+'-charge-396')+'"></section>').join('')
    await shot(b,'Widget-gauges',1440,900,`
        body{padding:30px 40px;background:linear-gradient(162deg,#0d2239 0%,#040c18 42%)}
        header,main{display:flex;justify-content:space-between;align-items:center}
        header{height:42px;font-size:30px;font-weight:500;color:#eff8ff}
        small{font-size:19px;color:#97badb;font-weight:400}
        h2{font-size:22px;font-weight:500;line-height:63px;color:#b8defc;white-space:pre}
        section{width:432px}.short{margin:24px auto 0}
    `,'<header>Battery display<small>Android widget &nbsp; · &nbsp; Simulated trip and charging</small></header><main>'+options+'</main>')
    const variants=[['drive','Shared trip'],['solo','BMW data only'],['charge','Charging']]
    for(const [id] of variants){
        fs.copyFileSync(file(aa,'panel-'+id+'-432.png'),file(target,'widget-'+id+'.png'))
    }
    const gallery=variants.map(([id,name])=>'<section><h2>'+name+'</h2><img src="'+source(aa,'panel-'+id+'-432')+'"><img class="short" src="'+source(aa,'panel-'+id+'-396')+'"></section>').join('')
    await shot(b,'Wayline-widgets',1440,900,`
        body{padding:32px 40px;background:linear-gradient(158deg,#0e2640 0%,#060f1d 35%)}
        header,main{display:flex;justify-content:space-between;align-items:center}
        header{height:40px;font-size:31px;font-weight:500;color:#ebf6ff}
        small{font-size:19px;color:#a2c5e6;font-weight:400}
        h2{font-size:21px;font-weight:450;line-height:57px;color:#b4ddff}
        section{width:432px}.short{margin:25px auto 0}
    `,'<header>Battery &nbsp; / &nbsp; Android Auto<small>Android test layouts &nbsp; · &nbsp; Simulated readings</small></header><main>'+gallery+'</main>')
}
;(async()=>{
    const b=await chromium.launch({headless:true,...(process.env.EDGE?{channel:'msedge'}:{})})
    try{
        const task=process.argv[2]
        if(!task||task==='auto'){await host(b);await widgets(b)}
        if(!task||task==='native')await lanes(b)
        if(!task||task==='native'||task==='contact')await contact(b)
        if(!task||task==='native'||task==='contact'||task==='controls')await controls(b)
    }finally{await b.close()}
})().catch(err=>{console.error(err);process.exitCode=1})
