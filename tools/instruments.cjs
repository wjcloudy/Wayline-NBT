// Rebuild the small offline mask atlas from the pinned MIT-licensed outline set.
// npm pack @tabler/icons@3.65.0 --ignore-scripts --pack-destination build
// node tools/instruments.cjs build/tabler-icons-3.65.0.tgz (requires Playwright)
const {execFileSync} = require('node:child_process')
const {createHash} = require('node:crypto')
const fs = require('node:fs'), os = require('node:os'), path = require('node:path')
const {chromium} = require(process.env.PW || 'playwright')
const names = {
    Speed:'gauge', Charge:'battery-3', Power:'bolt',
    Torque:'rotate-clockwise', Rpm:'rotate-360', Supply:'battery-automotive',
    Cell:'battery-vertical-3', Aux:'plug', Voltage:'circuit-voltmeter',
    Current:'circuit-ammeter', Motor:'circuit-motor', Regeneration:'battery-charging',
    Balance:'delta', Health:'activity-heartbeat', Heat:'temperature',
    Cold:'temperature-snow', Warm:'temperature-sun', Outside:'sun',
    Air:'air-conditioning', Climate:'car-fan', Time:'clock',
    Timer:'stopwatch', Date:'calendar-event', Range:'route',
    Route:'route-2', Road:'road', Goal:'target',
    Location:'map-pin', Arrival:'flag', Navigation:'navigation',
    Map:'map', Altitude:'mountain', Trip:'route-alt-left',
    Car:'car', Door:'car-door', Wheels:'wheel',
    Cabin:'armchair', Drive:'steering-wheel', Pedal:'angle',
    Brake:'circle-dot', Grip:'focus-2', Side:'arrows-horizontal',
    Forward:'arrows-vertical', Station:'charging-pile', Plug:'plug-connected',
    Efficiency:'leaf', Energy:'battery-eco', Cost:'currency-pound',
    Sample:'database', History:'history', Chart:'chart-line',
    Plot:'chart-grid-dots', Study:'school', Adjust:'adjustments-horizontal',
    Settings:'settings', Knob:'device-gamepad-2', Controls:'switch-3',
    Voice:'volume', Mic:'microphone', Phone:'device-mobile',
    Wireless:'antenna-bars-5', Network:'world', Traffic:'traffic-lights',
    Search:'search', Files:'folder', Save:'device-floppy',
    Download:'download', Refresh:'refresh', Sync:'arrows-exchange',
    Send:'send', Link:'link', Media:'music',
    Radio:'radio', Playlist:'playlist', Sound:'volume-2',
    Connection:'bluetooth', Source:'antenna', Diagnostics:'stethoscope',
    Report:'clipboard-list', Warning:'alert-triangle', Confirm:'circle-check',
    Error:'alert-circle', Wait:'hourglass', Data:'activity',
    Units:'cpu', Scan:'scan', Lock:'lock',
    Info:'info-circle', PowerOut:'arrow-up', PowerIn:'arrow-down',
    Note:'message', Menu:'layout-grid', Screen:'device-desktop',
    Layers:'stack-2', RouteOn:'map-route', AC:'circuit-source-ac',
    Input:'keyboard', Stop:'hand-stop', Arrow:'arrow-big-up-lines',
    Scale:'scale', Reference:'focus', TrafficTime:'clock-hour-4',
    PowerTrain:'circuit-oscilloscope',
}
const archive=process.argv[2]||'build/tabler-icons-3.65.0.tgz'
if(createHash('sha512').update(fs.readFileSync(archive)).digest('base64')!==
    '1ZtQLOzqKc9zOo+dSIjOzeL3WIlm7I9e6o2oMDI/cPcgHDPiO5srk58Oz9VkKeeNX0eQC0/F63RSF3QdgOLyyw==')
    throw Error('Expected @tabler/icons 3.65.0')
async function main(){
    const dir=fs.mkdtempSync(path.join(os.tmpdir(),'wayline-'))
    const browser=await chromium.launch({headless:true,...(process.env.EDGE?{channel:'msedge'}:{})})
    try{
        const sources=[...new Set(Object.values(names))].map(n=>'package/icons/outline/'+n+'.svg')
        execFileSync('tar',['-xf',path.resolve(archive),'-C',dir,'package/LICENSE',...sources])
        const read=file=>fs.readFileSync(path.join(dir,file),'utf8')
        const page=await browser.newPage()
        const svgs=Object.values(names).map(n=>read('package/icons/outline/'+n+'.svg'))
        const data=await page.evaluate(async svgs=>{
            const bytes=[]
            for(const svg of svgs)for(const side of [28,36]){
                const factor=5,size=factor*side
                const image=new Image()
                const src=svg.replace('width="24"','width="'+size+'"').replace('height="24"','height="'+size+'"')
                    .replace('stroke-width="2"','stroke-width="'+(side==28?1.65:1.55)+'"')
                image.src='data:image/svg+xml,'+encodeURIComponent(src)
                await image.decode()
                const canvas=document.createElement('canvas')
                canvas.width=canvas.height=size
                const ctx=canvas.getContext('2d')
                ctx.drawImage(image,0,0)
                const pix=ctx.getImageData(0,0,size,size).data
                let coverage=0
                for(let y=0;y<size;y+=factor)for(let x=0;x<size;x+=factor){
                    let a=0
                    for(let j=y;j<y+factor;j++)for(let i=x;i<x+factor;i++)a+=pix[(j*size+i)*4+3]
                    coverage+=a
                    bytes.push(Math.round(a/(factor*factor)))
                }
                if(coverage<size*size*5||coverage>size*size*180)throw Error('Unexpected mask '+svg.slice(0,260))
            }
            return bytes
        },svgs)
        fs.writeFileSync('assets/instruments.wli',Buffer.concat([Buffer.from(Object.keys(names).join(',')+'\n'),Buffer.from(data)]))
        fs.writeFileSync('assets/Tabler-LICENSE.txt','Tabler Icons 3.65.0\nhttps://tabler.io/icons\nOutline icons rasterised with a lighter stroke for the Wayline display.\n\n'+read('package/LICENSE'))
        console.log(svgs.length+' symbols in two sizes, '+data.length+' mask bytes')
    }finally{
        await browser.close()
        fs.rmSync(dir,{recursive:true,force:true})
    }
}
main().catch(error=>{console.error(error);process.exitCode=1})
