// The glass and paint come directly from Cycles. The comparison sheets
// render the same four projected tyre contacts used by the native viewer.
const fs = require('fs')
const readPoints = file => JSON.parse(fs.readFileSync(file.replace(/\.png$/i,'.json'), 'utf8')).ground
function floor(id, q, cx, cy, width, height, scale=1) {
  const project = (u,v) => [0,1].map(k => ((1-u)*((1-v)*q[0][k]+v*q[1][k]) +
      u*((1-v)*q[2][k]+v*q[3][k])).toFixed(2)).join(',')
  const pts=[project(-.15,.025),project(1.15,.025),project(1.15,.975),project(-.15,.975)]
  const ellipse=(x,y,w,h,blur,alpha) =>
    '<ellipse cx="'+x+'" cy="'+y+'" rx="'+w*scale+'" ry="'+h*scale+'" opacity="'+alpha+'" filter="url(#'+id+blur+')"/>'
  const blur=(name,sx,sy)=>'<filter id="'+id+name+'" x="-110%" y="-140%" width="320%" height="380%" color-interpolation-filters="sRGB"><feGaussianBlur stdDeviation="'+sx*scale+' '+sy*scale+'"/></filter>'
  return '<svg aria-hidden="true" style="position:absolute;inset:0;width:100%;height:100%" viewBox="'+
      [cx-width/2,cy-height/2,width,height].join(' ')+'" preserveAspectRatio="none">'+
      '<defs>'+blur('pan',23,6)+blur('soft',16,3.4)+blur('hard',6,1.4)+'</defs>'+
      '<polygon points="'+pts.join(' ')+'" fill="#00040c" opacity=".93" filter="url(#'+id+'pan)"/>'+
      '<g fill="#000309">'+q.map(([x,y])=>
          ellipse(x,y-2*scale,39,6.5,'soft',.77)+ellipse(x,y,21,3.3,'hard',.95)).join('')+'</g></svg>'
}
module.exports = {floor, readPoints}
