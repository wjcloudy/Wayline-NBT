// Compose a fresh store banner with the captures this build actually produced.
// All art, type and device frames are local. No running phone, car or hosted image API.
const fs=require('node:fs');
const path=require('node:path');
const assert=require('node:assert/strict');
const {chromium}=require(process.env.PW||'playwright');
const root=path.resolve(__dirname,'../..');
const guide=path.join(root,'build/guide');
const phone=path.resolve(root,process.argv[2]||'android-auto/app/build/auto-checks');
const app=path.join(root,'android-auto/app/src/main');
const width=2560,height=1024;
const data=(file,mime='image/png')=>'data:'+mime+';base64,'+fs.readFileSync(file).toString('base64');
const logo=fs.readFileSync(path.join(root,'release/icon.svg'),'utf8');
const monogram=logo.match(/<path id="[a-z]+" fill="#[a-f0-9]+" d="[0-9A-Za-z. ,\-]+"\s*\/>/gi);
assert.equal(monogram?.length,3,'Missing monogram paths');
const font=name=>data(path.join(app,'res/font/lato_'+name+'.ttf'),'font/ttf');
const night=data(path.join(app,'assets/wayline-night.png'));
const car=data(path.join(app,'res/drawable-nodpi/i3_studio.png'));
const drive=data(path.join(guide,'native/drive-ice.png'));
const home=data(path.join(phone,'phone.png'));
const scene=`<!doctype html><html lang="en"><meta charset="utf-8">
<style>
@font-face {font-family:Wayline;src:url(${font('regular')});font-weight:400}
@font-face {font-family:Wayline;src:url(${font('semibold')});font-weight:600}
* {box-sizing:border-box}
html,body {width:100%;height:100%;margin:0;overflow:hidden}
body {font:400 54px Wayline,sans-serif;color:#fff;position:relative;background:#020d20}
img {display:block;width:100%}
#night {position:absolute;inset:0;height:100%;object-fit:cover}
.light {
 position:absolute;inset:0;
 background:linear-gradient(#00061924,transparent 54%,#000c1d3d 86%,#000815a6),
   radial-gradient(ellipse 62% 77% at 77% 40%,#298aff47,transparent),
   radial-gradient(ellipse 32% 36% at 23% 66%,#508add30,transparent);
}
.name {position:absolute;top:176px;left:103px;display:flex;align-items:center;gap:28px;
 font-size:136px;line-height:1;font-weight:600;letter-spacing:-.05em;text-shadow:0 5px 36px #006fff44}
.name svg {width:136px;height:79px;transform:translateY(5px)}
.kicker {position:absolute;top:116px;left:111px;font-size:35px;letter-spacing:.16em;color:#98e8ff}
.kicker {display:flex;align-items:center}
.kicker span {display:inline-block;font-size:28px;padding:6px 14px 7px 18px;letter-spacing:.11em;
 margin-left:30px;border:2px solid #78dfff80;border-radius:11px;background:linear-gradient(#74d3ff22,#094f8f11);color:#b6ecff}
.host{position:absolute;top:420px;left:110px;color:#9ac9ec;font-size:38px}
.kicker i {margin:0 26px;border-left:2px solid #85d7ff78;display:inline-block;height:24px}
.sub {position:absolute;top:342px;left:110px;color:#e2f4ff;font-size:49px;letter-spacing:-.02em;line-height:1.18}
.device {position:absolute;background:linear-gradient(146deg,#bed8ea,#344256 28%,#445667 52%,#bbcfde 74%,#34435b);
 box-shadow:0 2px 3px #d7f3ff80 inset,0 0 2px #040b12,5px 11px 0 #06101c,7px 12px 3px #759ab7,4px 32px 69px #000b;
 isolation:isolate}
.frame {position:relative;overflow:hidden;background:#02060d;border:2px solid #101a24}
.frame:after {content:"";position:absolute;inset:0;
 background:linear-gradient(125deg,#d5f2ff1f,#d5f2ff05 19%,transparent 29%,transparent 72%,#8aeaff0a);
 box-shadow:inset 0 1px 2px #eaf7ff54;border-radius:inherit}
.dash {width:1334px;left:779px;top:237px;padding:4px;border-radius:42px;transform:perspective(3800px) rotateY(-8deg) rotateX(4deg) rotateZ(-2deg)}
.dash .frame {border-radius:39px;padding:25px 27px 26px}
.dash img {border-radius:5px}
.foot {position:absolute;left:847px;top:711px;width:1360px;height:150px;border-radius:50%;transform:rotate(-1deg);
 background:radial-gradient(ellipse,#000d 21%,#010b1cf2 48%,transparent 72%);filter:blur(13px)}
.reflection {position:absolute;top:793px;left:790px;width:1330px;height:167px;opacity:.21;overflow:hidden;
 filter:blur(12px);mask-image:linear-gradient(black,transparent)}
.reflection img {transform:scaleY(-1);transform-origin:center}
.handset {left:2109px;top:67px;width:366px;padding:5px;border-radius:61px;
 transform:perspective(2900px) rotateY(-11deg) rotateX(4deg) rotateZ(4deg)}
.handset .frame {border-radius:57px;padding:33px 9px 23px;background:#010918}
.handset .frame:before {position:absolute;content:"";width:15px;height:15px;border-radius:50%;background:#000410;
 box-shadow:0 0 0 1px #21527a,inset 0 1px 3px #256ca863;top:11px;left:calc(50% - 7px)}
.handset img {border-radius:12px}
.handset:after {position:absolute;content:"";bottom:18px;height:4px;background:#d6edffbb;left:34%;width:32%;border-radius:4px}
.under {position:absolute;left:2070px;top:842px;height:138px;width:428px;border-radius:50%;filter:blur(10px);
 background:radial-gradient(ellipse,#000 14%,#0008 51%,transparent 75%)}
.auto {position:absolute;left:5px;top:507px;width:837px}
.auto img {position:relative}
.auto:before {content:"";position:absolute;inset:0;
 background:radial-gradient(ellipse 13% 4.5% at 50% 95%,#000 5%,#000b 45%,transparent 97%),
    radial-gradient(ellipse 11% 4% at 84.5% 83%,#000 5%,#000c 46%,transparent 99%),
    radial-gradient(ellipse 12% 4% at 19% 89%,#000 5%,#000c 38%,transparent 98%),
    radial-gradient(ellipse 43% 10.5% at 43% 86%,#000 26%,#000c 65%,transparent 99%),
    radial-gradient(ellipse 37% 10% at 57% 80%,#000 26%,#000d 64%,transparent 99%)}
</style>
<body>
<img id="night" alt="" src="${night}">
<div class="light"></div>
<div class="kicker">BMW i3<i></i>NBT EVO<span>BETA</span></div>
<div class="name"><svg viewBox="20 70 214 116">${monogram.join('')}</svg>Wayline</div>
<div class="sub">EV navigation &amp; live car data</div>
<div class="host">Runs on NBT Manager</div>\n<div class="foot"></div>
<div class="reflection"><img alt="" src="${drive}"></div>
<div class="device dash"><div class="frame"><img alt="Drive with map" src="${drive}"></div></div>
<div class="under"></div>
<div class="device handset"><div class="frame"><img alt="Phone companion" src="${home}"></div></div>
<div class="auto"><img alt="" src="${car}"></div>
</body></html>`;
const stripHeight=1248;
const wide=name=>data(path.join(guide,'native',name+'.png'));
const product=(id,screen,title)=>'<div class="zone '+id+'"><h2>'+title+'</h2><div class="device dash"><div class="frame"><img alt="" src="'+wide(screen)+'"></div></div></div>';
// Start with the last few pixels of the same road and let their reflections
// dissipate into the cooler blue and warm studio lighting under the displays.
const continuation=scene.slice(0,scene.indexOf('</style>'))+`
body{background:
 radial-gradient(ellipse 55% 34% at 72% 83%,#bb451859,transparent),
 radial-gradient(ellipse 60% 37% at 76% 27%,#006e857a,transparent),
 radial-gradient(ellipse 70% 45% at 23% 33%,#084b9bd9,transparent),#010916}
.road {position:absolute;left:0;top:0;width:2560px;height:1024px;transform:scaleY(-1);
 mask-image:linear-gradient(to top,black 0, transparent 155px)}
.zone{position:absolute;width:1144px;top:78px;perspective:4800px}
.zone h2{font-size:54px;letter-spacing:-.023em;line-height:1.1;margin:0 0 31px;font-weight:600;
 text-align:center;text-shadow:0 3px 32px #020a16}
.zone h2:before{content:"";display:inline-block;width:12px;height:37px;transform:skewX(-16deg);margin-right:23px;border-radius:3px;
 background:linear-gradient(#cbf7ff,#4aaaff);box-shadow:0 0 27px #39abff9e}
.zone:before {content:"";position:absolute;top:91%;left:0;width:100%;height:144px;filter:blur(17px);opacity:.98;
 background:radial-gradient(ellipse closest-side,#000 10%,#000c 63%,transparent)}
.zone .dash{position:relative;top:auto;left:auto;width:100%;transform:none;border-radius:33px}
.zone .frame{padding:21px 23px 22px;border-radius:30px}
.charge{left:95px}
.charge .dash {transform:rotateY(10deg) rotateX(2deg) rotateZ(1deg)}
.economy{right:95px}
.economy .dash {transform:rotateY(-10deg) rotateX(2deg) rotateZ(-1deg)}
.economy h2:before{background:linear-gradient(#e6fff7,#11dfa9);box-shadow:0 0 27px #2cffc98f}
.performance{top:704px;left:1210px;width:1226px}
.performance .dash{transform:rotateY(-10deg) rotateZ(-1.8deg) rotateX(3deg)}
.performance h2 {position:absolute;left:-720px;top:134px;text-align:left;font-size:86px}
.performance h2:before{display:none}
.detail{position:absolute;left:494px;top:957px;font-size:45px;letter-spacing:-.013em;color:#d8e9fb;line-height:1.25}
.stats {position:absolute;left:498px;top:774px;font-size:31px;color:#ffb276;letter-spacing:.12em}
.locator {position:absolute;left:494px;top:1125px;font-size:40px;color:#8ddfff;letter-spacing:.012em}
.locator:before {content:"";position:absolute;left:-93px;top:26px;width:73px;height:3px;background:linear-gradient(90deg,#91deff77,#91deff)}
.locator:after {content:"";position:absolute;left:-88px;top:20px;width:13px;height:13px;border-radius:50%;background:#93e4ff;box-shadow:0 0 19px #39aeff}
.finder {position:absolute;left:139px;top:675px;width:238px;padding:4px;border-radius:39px;
 transform:perspective(2000px) rotateY(11deg) rotateZ(-5deg);box-shadow:0 24px 70px #000c, -5px 2px 7px #5581a363}
.finder .frame {padding:22px 5px 12px;border-radius:37px}
.finder .frame:before {top:7px;width:10px;height:10px;left:calc(50% - 5px)}
.finder:after {height:3px;bottom:11px}
.shine {position:absolute;left:0;top:570px;width:100%;height:678px;mask-image:linear-gradient(transparent, black 39%,black 78%,transparent)}
</style><body>
<div class="road"><img id="night" alt="" src="${night}"><div class="light"></div></div>
<svg class="shine" viewBox="0 0 2560 678" fill="none">
<defs><linearGradient id="edge"><stop stop-color="#419ef2"/><stop offset=".4" stop-color="#183750"/><stop offset=".64" stop-color="#ff7a23"/><stop offset="1" stop-color="#fff0c7"/></linearGradient></defs>
<g stroke="url(#edge)" stroke-width="2" opacity=".46">
 ${Array.from({length:26},(_,i)=>'<path opacity="'+(.09+.71*Math.pow(1-i/26,3))+'" d="M -50 '+(357+i*10)+' Q 520 '+(755-i*5)+' 1530 '+(566-i*9)+' T 2650 '+(355-i*5)+'"/>').join('')}
</g></svg>
${product('charge','charging','Charging curve')}
${product('economy','efficiency','Efficiency by speed and temperature')}
<div class="stats">DRIVE &nbsp; / &nbsp; EMBER</div>
<div class="locator">Charger finder</div>
<div class="detail">Power and regeneration<br>with 60-second peaks</div>
${product('performance','instruments','Performance')}
<div class="device handset finder"><div class="frame"><img alt="Charger finder" src="${data(path.join(phone,'phone-chargers.png'))}"></div></div>
</body></html>`;

(async()=>{
 const browser=await chromium.launch({headless:true,...(process.env.CHROME?{executablePath:process.env.CHROME}:process.env.EDGE?{channel:'msedge'}:{})});
 try{
    const page=await browser.newPage({viewport:{width,height},deviceScaleFactor:1});
    await page.route(/^https?:/,route=>route.abort());
    await page.setContent(scene);
    const report=await page.evaluate(async()=>{
      await Promise.all(Array.from(document.images,img=>img.decode()));
      await document.fonts.ready;
      const rect=selector=>document.querySelector(selector).getBoundingClientRect().toJSON();
      return {
        images:Array.from(document.images,i=>[i.naturalWidth,i.naturalHeight]),
        fonts:Array.from(document.fonts,f=>f.status),
        auto:rect('.auto'),screen:rect('.dash img'),name:rect('.name'),sub:rect('.sub'),dash:rect('.dash'),handset:rect('.handset')
      };
    });
    assert.deepEqual(report.fonts,['loaded','loaded']);
    assert.deepEqual(report.images[2],[1440,540]);
    assert.deepEqual(report.images[3],[412,920]);
    assert(report.sub.right+52<report.dash.left&&report.name.right+52<report.dash.left,'Title collides with the screen');
    assert(report.handset.right<=width&&report.handset.bottom<=height&&report.handset.top>=0,'Phone extends beyond banner');
    assert(report.auto.left+.902*report.auto.width+10<report.screen.left,'Vehicle covers the map attribution');
    await page.screenshot({path:path.join(guide,'header.png'),animations:'disabled'});
    console.log('PASS Wayline header · '+width+' × '+height+' · NBT simulator and handset');
    await page.setViewportSize({width,height:stripHeight});
    await page.setContent(continuation);
    const second=await page.evaluate(async()=>{
      await Promise.all(Array.from(document.images,img=>img.decode()));
      await document.fonts.ready;
      const rect=sel=>document.querySelector(sel).getBoundingClientRect().toJSON();
      return {panels:Array.from(document.querySelectorAll('.zone img'),i=>[i.naturalWidth,i.naturalHeight]),
        rects:['.charge .dash','.economy .dash','.performance .dash','.finder','.detail','.performance h2','.locator'].map(rect)};
    });
    assert.deepEqual(second.panels,Array(3).fill([1440,540]));
    const [charger,efficiency,performance,finder,detail,title,location]=second.rects;
    for(const r of second.rects)assert(r.left>=0&&r.top>=0&&r.right<width&&r.bottom<stripHeight,'Clipped strip artwork');
    assert(charger.right<efficiency.left&&Math.max(charger.bottom,efficiency.bottom)<Math.min(performance.top,finder.top));
    assert(location.top>detail.bottom&&location.right<performance.left&&location.left>finder.right);
    assert(finder.right<detail.left&&title.right<performance.left&&detail.right<performance.left);
    await page.screenshot({path:path.join(guide,'features.png'),animations:'disabled'});
    console.log('PASS second banner · three dashboard views and the charger finder');
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});
