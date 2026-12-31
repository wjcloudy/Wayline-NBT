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
<div class="kicker">BMW i3<i></i>NBT EVO</div>
<div class="name"><svg viewBox="20 70 214 116">${monogram.join('')}</svg>Wayline</div>
<div class="sub">EV navigation &amp; live car data</div>
<div class="foot"></div>
<div class="reflection"><img alt="" src="${drive}"></div>
<div class="device dash"><div class="frame"><img alt="Drive with map" src="${drive}"></div></div>
<div class="under"></div>
<div class="device handset"><div class="frame"><img alt="Phone companion" src="${home}"></div></div>
<div class="auto"><img alt="" src="${car}"></div>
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
 }finally{await browser.close()}
})().catch(error=>{console.error(error);process.exitCode=1});
