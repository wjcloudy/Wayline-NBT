// Minimal MVT reader for the small set of OpenMapTiles layers used in the route overview.
function tileData(bytes,buildings=false){
 const text=new TextDecoder(), layers=Array.from({length:11},()=>[]);
 function reader(b){
   let i=0;
   function num(){
     let n=0,k=1;
     for(let count=0;count<10;count++){
       if(i>=b.length)throw Error('Truncated tile');
       const v=b[i++];n+=(v&127)*k;
       if(v<128)return n;k*=128;
     }
     throw Error('Bad integer');
   }
   function fields(fn){
     while(i<b.length){
       const tag=num(),w=tag&7;
       if(w===0)fn(tag>>3,num());
       else if(w===2){const size=num();fn(tag>>3,b.subarray(i,i+size));i+=size}
       else if(w===5)i+=4;
       else if(w===1)i+=8;
       else throw Error('Unsupported wire type');
     }
   }
   return {num,fields,more:()=>i<b.length};
 }
 reader(bytes).fields((tag,layer)=>{
   if(tag!==3)return;
   let name,extent=4096;
   const keys=[],values=[],features=[];
   reader(layer).fields((k,v)=>{
     if(k===1)name=text.decode(v);
     if(!(buildings&&name==='building')&&!['landcover','landuse','water','waterway','transportation','transportation_name','place','park'].includes(name))return;
     if(k===2)features.push(v);
     if(k===3)keys.push(text.decode(v));
     if(k===4)reader(v).fields((n,a)=>values.push(n===1?text.decode(a):n===6?(a>>>1)^-(a&1):a));
     if(k===5)extent=v;
   });
   for(const f of features){
     let geo;const attrs=Object.create(null);
     reader(f).fields((k,v)=>{
       if(k===2){let r=reader(v);while(r.more())attrs[keys[r.num()]]=values[r.num()]}
       if(k===4)geo=v;
     });
     let c=attrs.class,level=-1;
     if(name==='landuse' && ['residential','suburb','commercial','industrial'].includes(c))level=0;
     if(name==='landcover' && ['wood','forest','grass'].includes(c))level=1;
     if(name==='park' && ['nature_reserve','national_park'].includes(c))level=1;
     if(name==='building')level=10;
     if(name==='water')level=2;
     if(name==='waterway' && c==='river')level=3;
     if(name==='transportation'){
       if(['minor','tertiary','secondary','service','residential','unclassified'].includes(c))level=4;
       if(c==='primary')level=5;
       if(c==='trunk'||c==='motorway')level=6;
     }
     if(name==='place' && ['city','town','village'].includes(c) && attrs.name)level=c==='city'?8:7;
     if(name==='transportation_name'&&(attrs.ref||attrs.name)&&!['path','track','service'].includes(c))level=9;
     if(level<0||!geo)continue;
     const r=reader(geo),delta=()=>{let a=r.num();return (a>>>1)^-(a&1)};
     let x=0,y=0,path;
     while(r.more()){
       const cmd=r.num(),op=cmd&7,count=cmd>>>3;
       if(op===7)continue;
       if(op!==1 && op!==2)break;
       for(let j=0;j<count;j++){
         x+=delta();y+=delta();
         if(op===1){
           path=level===10?[Number(attrs.render_height)||6]:[];layers[level].push(path);
           if(level>=7&&level<=9)path.push((level===9&&attrs.ref)||attrs['name:en']||attrs.name,c);
         }
         path.push(Math.round(x*4096/extent),Math.round(y*4096/extent));
       }
     }
   }
 });
 // Height followed by xy pairs for each ring, shared by flat and elevated views.
 if(!layers[10].length)layers[10]=null;
 return layers;
}
