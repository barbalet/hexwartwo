function drawMapKey(container,includeDestroyed=true){
  const {hex,line}=Atlas;
  const items={p:'Open ground',f:'Forest',h:'Hills',m:'Mountains',a:'High peaks',w:'Marsh',d:'Desert',l:'Water',border:'Border',river:'River',capital:'Capital',town:'Town / site',major:'Major city',road:'Main road',bridge:'Bridge',broken:'Blown bridge'};
  if(!includeDestroyed)delete items.broken;
  for(const [k,name] of Object.entries(items)){
    const div=document.createElement('div'),cv=document.createElement('canvas');
    cv.width=cv.height=72;
    const c=cv.getContext('2d');c.translate(36,36);c.scale(33,33);
    if(Atlas.colors[k]){
      hex(c,0,0);c.fillStyle=Atlas.colors[k];c.fill();c.strokeStyle='#566656';c.lineWidth=.055;c.stroke();Atlas.glyph(c,k,0,0,0);
    }else if(k==='bridge'||k==='broken'){
      line(c,[0,-.89,0,.89],'#10668e',.18);
      line(c,[-.96,0,.96,0],'#432619',.32);line(c,[-.96,0,.96,0],'#ffba36',.16);
      Atlas.bridgeIcon(c,0,0,0,k==='broken',2.54);
    }else if(k==='road'){
      const p=new Path2D();p.moveTo(-.97,.33);p.lineTo(-.34,-.1);p.lineTo(.34,.16);p.lineTo(.97,-.27);
      Atlas.roadLine(c,p,6);
    }else if(k==='river'||k==='border'){
      line(c,[-.95,.3,-.34,-.1,.3,.1,.95,-.34],k==='river'?'#10668e':Atlas.red,k==='river'?.26:.21);
    }else{
      c.scale(1.1,1.1);Atlas.marker(c,0,0,k==='town'?0:k==='major'?1:2);
    }
    div.append(cv,name);container.append(div);
  }
}
