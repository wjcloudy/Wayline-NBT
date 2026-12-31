// Package verified, native-resolution Google DHU and NBT captures for offline viewing.
const fs = require("node:fs");
const path = require("node:path");
const {pathToFileURL} = require("node:url");
const folder = path.resolve(__dirname, "../../previews/dhu");
const out = path.resolve(__dirname, "../../release/dhu");
const preview = path.join(folder,"index.html");
const destination = path.join(out,"Wayline-i3-screens.html");
const html=fs.readFileSync(path.join(__dirname,"gallery-template.html"),"utf8");
const scenes=JSON.parse(html.split("const scenes=")[1].split(";\nconst embedded=")[0]);
let images={};
for(const [,id] of scenes){
    if(!/^[a-z0-9_-]+$/.test(id)||images[id])throw Error("Bad or duplicate capture id "+id);
    const data=fs.readFileSync(path.join(folder,id+".png"));
    const w=data.readUInt32BE(16),h=data.readUInt32BE(20);
    if(![1440,870,472].includes(w)||h!==540)throw Error("Unexpected size for "+id);
    images[id]="data:image/png;base64,"+data.toString("base64");
}
fs.mkdirSync(out,{recursive:true});
fs.writeFileSync(preview,html);
fs.writeFileSync(destination,html.replace("const embedded={};","const embedded="+JSON.stringify(images)+";"));
console.log("Packaged "+scenes.length+" screens");
async function verify(){
    const {chromium}=require(process.env.PW||"playwright");
    const browser=await chromium.launch({executablePath:process.env.CHROME||undefined,headless:true});
    try{
        for(const [name,f,w,h] of [["desktop",destination,1536,970],["mobile",preview,410,877]]){
            const page=await browser.newPage({viewport:{width:w,height:h}});
            const errors=[];
            page.on("pageerror",e=>errors.push(e.message));
            await page.goto(pathToFileURL(f).href);
            await page.evaluate(async()=>Promise.all(Array.from(document.images).map(img=>img.decode())));
            if(await page.locator("#film button").count()!==scenes.length)throw Error("Wrong capture count");
            for(let k=0;k<scenes.length;k++){
                const id=scenes[k][1];
                const ok=await page.evaluate(async expected=>{
                    const img=document.getElementById("screen");
                    await img.decode();
                    return img.naturalWidth>0&&img.naturalHeight===540&&
                        location.hash==="#"+expected&&document.documentElement.scrollWidth<=innerWidth+1&&
                        document.querySelectorAll("[aria-current=true]").length===2;
                },id);
                if(!ok)throw Error("Gallery navigation failed at "+id);
                if(k===0||id==="aa-compact")await page.screenshot({path:path.join(__dirname,"../../build/dhu/"+name+"-"+id+".png")});
                await page.keyboard.press("ArrowRight");
            }
            await page.keyboard.press("ArrowLeft");
            if(!page.url().endsWith("#"+scenes.at(-1)[1]))throw Error("Gallery wrap failed");
            await page.getByRole("button",{name:"Battery",exact:true}).click();
            if(!page.url().endsWith("#"+scenes.find(s=>s[0]==="Battery")[1]))throw Error("Battery tab failed");
            await page.locator("#film button").nth(1).click();
            if(!page.url().endsWith("#"+scenes[1][1]))throw Error("Selection failed");
            if(errors.length)throw Error(errors.join("\n"));
            await page.close();
            console.log("PASS "+name+" captions, PNGs, previous, next and tabs");
        }
    }finally{await browser.close()}
}
if(process.argv.includes("--verify"))verify().catch(e=>{console.error(e);process.exitCode=1;});
