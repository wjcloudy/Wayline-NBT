// Ground is a pitched map plane. The screen layer uses the same perspective
// for elevated roofs, symbols and labels, which remain upright and legible.
const ground=document.getElementById('ground'),groundCtx=ground.getContext('2d');
const viewButton=document.getElementById('viewMode');
let preferDepth=localStorage.getItem('mapView')!=='flat';
function viewControl(){
 viewButton.setAttribute('aria-pressed',String(preferDepth));
 viewButton.title=preferDepth?'Switch to 2D':'Switch to 3D';
 viewButton.setAttribute('aria-label',viewButton.title);
}
viewControl();
viewButton.onclick=()=>{
 preferDepth=!preferDepth;
 localStorage.setItem('mapView',preferDepth?'depth':'flat');
 viewControl();refreshMap();
};

const defaultTilt=62, minTilt=35, maxTilt=70;
function readTilt(value){
 const degrees=Number(value);
 return Number.isInteger(degrees)&&degrees>=minTilt&&degrees<=maxTilt?degrees:defaultTilt;
}
let cameraTilt=readTilt(localStorage.getItem('cameraTilt'));
function drivePitch(speed,metres){
 const cruise=Math.min(1,Math.max(0,((speed||0)-35)/75));
 const turn=metres>0?Math.max(0,1-metres/380):0;
 const road=cameraTilt-5*(1-cruise);
 return (road*(1-turn)+29*turn)*Math.PI/180;
}

function mapLens(W,H,cx,cy,top,pitch){
 const sin=Math.sin(pitch),cos=Math.cos(pitch);
 // At a steeper pitch the upper screen can look beyond the painted plane.
 // Keep the far edge within its width and depth, with room to pan.
 const ahead=Math.max(0,cy-top*.54);
 const focal=Math.max(310,W*.78,ahead*2.3,ahead*1.8*Math.tan(pitch),
   ahead*sin/Math.max(.015,cos-ahead/(cy+1.46*H)));
 function project(x,y,z=0){
   const dy=y-cy;
   const d=1/Math.max(.08,1-(dy*sin+z*cos)/focal);
   return [cx+(x-cx)*d,cy+(dy*cos-z*sin)*d];
 }
 function inverse(x,y){
   const dy=(y-cy)/Math.max(.12,cos+(y-cy)*sin/focal);
   return [cx+(x-cx)*(1-dy*sin/focal),cy+dy];
 }
 return {project,inverse,focal,pitch};
}

// Use one padded road surface for both cameras. Reproject the painted streets
// while the new viewport is covered, keeping dynamic labels and navigation live.
let paintedGround=null;
function prepareGround(W,H,cx,cy,dpr,color,depth){
 const padX=Math.ceil(W*(depth?.84:.22)),padY=Math.ceil(H*(depth?1.6:.22));
 // Reserve ground behind the car as well. Keep the bitmap dimensions
 // stable across speed and turn changes, under the same pixel budget.
 const bottom=Math.max(.32*H,Math.max(.52*H,H-cy)*(1/Math.cos(cameraTilt*Math.PI/180)-1)+H*.06);
 const w=W+2*padX,h=H+padY+(depth?Math.ceil(bottom):padY);
 const r=Math.min(dpr,depth?1.4:2,Math.sqrt(3000000/(w*h)),4096/w,4096/h);
 if(ground.width!==Math.ceil(w*r)||ground.height!==Math.ceil(h*r)){
   ground.width=Math.ceil(w*r);ground.height=Math.ceil(h*r);
 }
 const style=ground.style;
 style.width=w+'px';style.height=h+'px';
 style.left=-padX+'px';style.top=-padY+'px';
 style.transformOrigin=(cx+padX)+'px '+(cy+padY)+'px';
 const sx=ground.width/w,sy=ground.height/h;
 groundCtx.setTransform(sx,0,0,sy,padX*sx,padY*sy);
 groundCtx.fillStyle=color;groundCtx.fillRect(-padX,-padY,w,h);
 return {w,h,padX,padY};
}
function coveredByGround(view,blocks,corners,n,flowCoords){
 const old=paintedGround;
 if(!old||old.W!==view.W||old.H!==view.H||old.dpr!==view.dpr||old.cy!==view.cy||
    old.depth!==view.depth||old.night!==night||old.z!==view.z||old.flow!==view.flow||
    old.trip!==view.trip||old.version!==view.version||Math.abs(view.scale/old.scale-1)>.08||
    (view.flow && old.flowRevision!==flowRevision))return false;
 if(view.flow){
   // Traffic expires independently of the road layer, including tiles
   // where no base geometry has arrived yet.
   const now=Date.now();
   for(const [key] of flowCoords){
     const tile=flowTiles.get(key);
     if(!old.flowKeys.has(key)||!tile||now-tile.time>=120000)return false;
   }
 }
 // Tile loads, retries and cache replacement must be visible immediately.
 for(const block of blocks)if(!old.tiles.has(block[0]))return false;
 const c=Math.cos(old.angle),s=Math.sin(old.angle);
 for(const [x,y] of corners){
   const dx=(x/n-old.center[0])*old.scale,dy=(y/n-old.center[1])*old.scale;
   const u=old.cx+c*dx-s*dy+old.padX,v=old.cy+s*dx+c*dy+old.padY;
   if(u< -1||u>old.w+1||v< -1||v>old.h+1)return false;
 }
 return true;
}
function presentGround(c,view,lens){
 const old=paintedGround;
 const co=Math.cos(view.angle),si=Math.sin(view.angle);
 const x=(old.center[0]-view.center[0])*view.scale,y=(old.center[1]-view.center[1])*view.scale;
 const dx=x*co-y*si,dy=x*si+y*co,angle=view.angle-old.angle,k=view.scale/old.scale;
 if(view.depth){
   ground.style.transform=`perspective(${lens.focal}px) rotateX(${lens.pitch}rad) translate(${dx}px,${dy}px) rotate(${angle}rad) scale(${k})`;
 }else{
   c.save();c.translate(view.cx+dx,view.cy+dy);c.rotate(angle);c.scale(k,k);
   c.drawImage(ground,-old.padX-old.cx,-old.padY-old.cy,old.w,old.h);c.restore();
 }
}

// Cache footprint bounds in tile coordinates, then cull before projecting vertices.
const roofCache=new WeakMap();
function footprints(data){
 if(roofCache.has(data))return roofCache.get(data);
 const result=[];
 for(const ring of data[10]){
   let l=Infinity,r=-Infinity,t=Infinity,b=-Infinity;
   for(let i=1;i<ring.length;i+=2){
     l=Math.min(l,ring[i]);r=Math.max(r,ring[i]);
     t=Math.min(t,ring[i+1]);b=Math.max(b,ring[i+1]);
   }
   const x=(l+r)/2,y=(t+b)/2;
   if(ring.length>=7&&x>=0&&y>=0&&x<4096&&y<4096)
     result.push({ring,x,y,radius:Math.hypot(r-l,b-t)/2});
 }
 roofCache.set(data,result);
 return result;
}

function drawBuildings(c,blocks,ts,rotate,lens,W,H,top,metre,night,angle,cy){
 const cx=W/2,tilt=Math.cos(lens.pitch);
 if(ts<350)return 0;
 const visible=[],unit=ts/4096;
 // Preserve flat footprints on the base layer. Extrude nearby, readable roofs
 // first instead of tracing thousands of tiny distant walls every frame.
 const co=Math.cos(angle),si=Math.sin(angle),slope=Math.sin(lens.pitch)/lens.focal;
 for(const [data,x,y] of blocks){
   if(!data[10])continue;
   for(const f of footprints(data)){
     const radius=unit*f.radius;
     if(radius<3)continue;
     const dx=x+unit*f.x-cx,dy=y+unit*f.y-cy;
     const rx=co*dx-si*dy,ry=si*dx+co*dy;
     const d=1/Math.max(.08,1-ry*slope),size=radius*d;
     if(size<4||Math.abs(rx)*d>cx+size*2)continue;
     const sy=cy+ry*tilt*d;
     if(sy<top-12-size||sy>H+55+size)continue;
     visible.push({ring:f.ring,x,y,depth:ry,score:size*(1+sy/H)});
   }
 }
 if(visible.length>250){
   visible.sort((a,b)=>b.score-a.score);
   visible.length=250;
 }
 visible.sort((a,b)=>a.depth-b.depth);
 const colors=night?['#182a40','#273e55','#38536e','#476580']:['#9bacba','#bdcbd5','#f8fafb','#d3dde4'];
 c.save();c.lineJoin='round';c.lineWidth=.65;
 c.globalAlpha=Math.min(1,(ts-350)/100,lens.pitch*3);
 for(const {ring,x,y} of visible){
   const z=Math.min(40,Math.max(5,ring[0])*1.8*metre);
   const roof=[],foot=[];
   for(let i=1;i<ring.length;i+=2){
     const [u,v]=rotate(x+unit*ring[i],y+unit*ring[i+1]);
     roof.push(lens.project(u,v,z));foot.push(lens.project(u,v));
   }
   // Two wall shades give adjoining facades a readable edge at driving zoom.
   for(let side=0;side<2;side++){
     c.beginPath();
     for(let i=0,j=roof.length-1;i<roof.length;j=i++){
       const a=foot[j],b=foot[i];
       if(Number((b[0]-a[0])*(b[1]-a[1])>0)!==side)continue;
       c.moveTo(...a);c.lineTo(...b);c.lineTo(...roof[i]);c.lineTo(...roof[j]);c.closePath();
     }
     c.fillStyle=colors[side];c.fill();
   }
   c.beginPath();for(const p of roof)c.lineTo(...p);c.closePath();
   c.fillStyle=colors[2];c.fill();c.strokeStyle=colors[3];c.stroke();
 }
 c.restore();
 return visible.length;
}
function mist(c,w,top,night,pitch){
 const end=top+39,fade=c.createLinearGradient(0,0,0,end);
 const tint=night?'#152b44':'#e1f0fc';
 fade.addColorStop(0,tint);fade.addColorStop(Math.max(0,(top-16)/end),tint);fade.addColorStop(1,tint+'00');
 c.save();c.globalAlpha=Math.min(1,pitch*3);c.fillStyle=fade;c.fillRect(0,0,w,end);c.restore();
}

// Pitch, bearing, anchor and log zoom transition together on entering / leaving overview.
let flight=null;
function overviewFlight(prev,tracking,s,now,instant){
 const continuous=prev&&prev.trip===s.tripId&&prev.version===s.routeVersion&&prev.valid&&s.valid;
 if(instant||!continuous)flight=null;
 else if(prev.tracking!==tracking)flight={from:prev,time:now};
 if(!flight)return null;
 const t=Math.min(1,(now-flight.time)/420);
 if(t>=1){flight=null;return null}
 return {from:flight.from,t:t*t*(3-2*t)};
}

function ribbon(c,points,lens,cy,night,W,H){
 const widths=points.map(([,y])=>Math.max(.36,Math.min(1.5,1+(y-cy)*Math.tan(lens.pitch)/lens.focal)));
 for(const [r,color] of [[8,'#11367528'],[6.5,'#ffffff'],[5.4,night?'#2753c9':'#103cbe'],[3.6,night?'#83c8ff':'#3887ff']]){
   c.beginPath();
   for(let i=1;i<points.length;i++){
     const [x,y]=points[i-1],[u,v]=points[i],length=Math.hypot(u-x,v-y);
     if(length<.01||x< -15&&u< -15||x>W+15&&u>W+15||y< -15&&v< -15||y>H+15&&v>H+15)continue;
     const a=r*widths[i-1],b=r*widths[i],nx=(y-v)/length,ny=(u-x)/length;
     c.moveTo(x+a*nx,y+a*ny);c.lineTo(x-a*nx,y-a*ny);
     c.lineTo(u-b*nx,v-b*ny);c.lineTo(u+b*nx,v+b*ny);c.closePath();
     c.moveTo(u+b,v);c.arc(u,v,b,0,Math.PI*2);
   }
   c.fillStyle=color;c.fill();
 }
}
