// Capture only the actual Google DHU viewport. No scaling or UI added.
const { chromium } = require(process.env.PW || "playwright");
const { pathToFileURL } = require("node:url");
const fs = require("node:fs");
const path = require("node:path");
const base = path.join(__dirname,"../../build/dhu/shots");
async function run() {
  const browser = await chromium.launch({executablePath:process.env.CHROME || undefined, headless:true});
  try {
    const page = await browser.newPage({viewport:{width:1920,height:1080}, deviceScaleFactor:1});
    for (const id of process.argv.slice(2)) {
      if (!/^[a-z0-9_-]{1,50}$/.test(id)) throw Error("Invalid capture name");
      const source = path.join(base, id+".png");
      const raw = fs.readFileSync(source);
      if(raw.readUInt32BE(16)!==1920||raw.readUInt32BE(20)!==1080) throw Error("Unexpected encoder dimensions");
      await page.goto(pathToFileURL(source).href);
      // A projected message can arrive while testing a route. Never package
      // a capture if a notification covers the top of the Wayline surface.
      const covered=await page.evaluate(()=>{
        const canvas=document.createElement("canvas");canvas.width=780;canvas.height=174;
        const ctx=canvas.getContext("2d");ctx.drawImage(document.images[0],-798,-286);
        const pixels=ctx.getImageData(0,0,780,174).data;
        let neutral=0;
        for(let k=0;k<pixels.length;k+=32){
          const [r,g,b]=[pixels[k],pixels[k+1],pixels[k+2]];
          if(r>=36&&r<=47&&Math.abs(r-b)<=2&&Math.abs(r-g)<=2)neutral++;
        }
        return neutral>780*174/8*.64;
      });
      if(covered)throw Error("Possible notification over "+id+"; skip and retake");
      await page.screenshot({path:path.join(base,id+".view.png"),clip:process.env.DHU_SMALL_MAP ? {x:240,y:270,width:472,height:540} : process.env.DHU_WIDE_MAP ? {x:721,y:270,width:870,height:540} : process.env.DHU_DOCK ? {x:721,y:270,width:959,height:540} : process.env.DHU_LAUNCHER ? {x:725,y:270,width:870,height:540} : {x:240,y:270,width:1440,height:540}});
    }
  } finally {await browser.close();}
}
run().catch(err=>{console.error(err.message);process.exitCode=1;});
