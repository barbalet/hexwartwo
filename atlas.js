// The printed sheet and interactive board share all terrain, edges and markers.
const Atlas = (() => {
  const {x,y,vx,vy,S,cols,rows,neighbors,country,water,river,width,height}=Grid;
  const {terrain,owners}=BOARD;
  const ink='#213c3d', paper='#f9f0d8', red='#9b3b2f';
  const colors={
    p:'#dedbb0', f:'#8fae80', h:'#c7b37b', m:'#af8861', a:'#baa48c',
    d:'#e8c48b', w:'#91bc9d', l:'#8bc4ca', c:'#acd4ce', s:'#7ab1bc', o:'#6095a7'
  };
  // A reproducible subtle offset within each terrain color.
  const shade = (hex,n) => '#'+hex.slice(1).match(/../g)
    .map(k=>Math.min(255,Math.max(0,parseInt(k,16)+n)).toString(16).padStart(2,'0')).join('');
  const variation = i => ((Math.imul(i^0x48a1,0x85ebca6b)>>>16)^Math.imul(971,i))>>>0;
  const fills=Array.from(terrain,(t,i)=>shade(colors[t],(variation(i)%13-6)*(water(i)?.5:1)|0));
  function hex(ctx,u,v,size=1) {
    ctx.beginPath();
    for(let j=0;j<6;j++) ctx.lineTo(u+vx[j]*size,v+vy[j]*size);
    ctx.closePath();
  }
  function line(ctx,path,color,weight,fill) {
    ctx.beginPath();
    for(let j=0;j<path.length;j+=2) ctx.lineTo(path[j],path[j+1]);
    if(fill){ctx.closePath();ctx.fillStyle=fill;ctx.fill();}
    if(weight){ctx.strokeStyle=color;ctx.lineWidth=weight;ctx.stroke();}
  }
  function disk(ctx,u,v,r,fill,color,weight){
    ctx.beginPath();ctx.arc(u,v,r,0,2*Math.PI);
    if(fill){ctx.fillStyle=fill;ctx.fill();}
    if(weight){ctx.strokeStyle=color;ctx.lineWidth=weight;ctx.stroke();}
  }
  function glyph(c,t,u,v,seed){
    c.save();c.translate(u,v);
    if(t==='f'){
      const tree=(a,b,s)=>{
        c.save();c.translate(a,b);c.scale(s,s);
        line(c,[0,.07,0,.21],'#3c6248',.054);
        line(c,[-.2,.08,-.09,-.12,-.16,-.12,0,-.42,.16,-.12,.09,-.12,.2,.08],
          '#3c6248',.031,'#61865e');
        line(c,[0,-.35,0,.04,-.14,.04],null,0,'#b3c795');c.restore();
      };
      tree(-.32,.14,.87);tree(.28,.13,1);tree(-.04,-.13,1.08);
    }else if(t==='m'||t==='a'){
      const peak=(a,b,s)=>{
        c.save();c.translate(a,b);c.scale(s,s);
        line(c,[-.48,.27,-.04,-.41,.07,-.4,.51,.27],'#765b41',.046,'#9e7855');
        line(c,[-.42,.25,-.03,-.39,.035,-.15,-.06,-.07,.01,.02,-.13,.22],null,0,'#e2c292');
        if(t==='a')line(c,[-.3,-.03,-.04,-.41,.07,-.4,.29,-.05,.11,-.13,.03,-.01,-.09,-.14],null,0,'#fff7dd');
        c.restore();
      };
      peak(.26,.12,.76);peak(-.16,.02,1.05);
    }else if(t==='h'){
      c.strokeStyle='#92713f';c.lineWidth=.046;
      for(const [a,b,s] of [[-.16,-.04,.29],[.14,.18,.34]]){
        c.beginPath();c.moveTo(a-s,b);c.quadraticCurveTo(a,b-.33,a+s,b);c.stroke();
      }
    }else if(t==='w'){
      for(const d of [0,.19])line(c,[-.43,d,.43,d],'#467969',.045);
      for(const d of [-.24,0,.24])line(c,[0,0,d,-.27-(d===0?.12:0)],'#426853',.046);
    }else if(t==='d'){
      for(let j=0;j<5;j++){
        const a=variation(j+seed),b=variation(j+seed+5);
        disk(c,(a%97)/108-.45,(b%91)/155-.3,.034,'#b38c53');
      }
    }
    c.restore();
  }
  function marker(c,u,v,rank){
    c.save();c.translate(u,v);
    const r=[1.12,1.67,1.66][rank];c.scale(r,r);u=v=0;
    if(rank)disk(c,u,v,rank===2?.48:.35,paper,red,.036);

    if(rank===2){
      disk(c,u,v,.39,paper,ink,.062);disk(c,u,v,.305,red);
      const star=[];
      for(let k=0;k<10;k++){
        const a=k*Math.PI/5,r=k%2?.109:.248;
        star.push(u+Math.sin(a)*r,v-Math.cos(a)*r);
      }
      line(c,star,null,0,paper);
    }else if(rank===1){
      disk(c,u,v,.265,paper,ink,.046);disk(c,u,v,.17,red);
    }else disk(c,u,v,.146,ink,paper,.043);
    c.restore();
  }
  function text(c,str,u,v,size,font,color,align='center',halo='',stroke=.14,tracking=0){
    c.save();c.translate(u,v);c.scale(.01,.01);
    c.font=font.replace('@',size*100+'px');
    c.textBaseline='middle';c.textAlign=align;
    if(tracking) c.letterSpacing=tracking*100+'px';
    if(halo){ c.strokeStyle=halo;c.lineWidth=stroke*100;c.lineJoin='round';c.strokeText(str,0,0); }
    c.fillStyle=color;c.fillText(str,0,0);c.restore();
  }
  const serif='bold @ Georgia,serif',sans='bold @ Arial,sans-serif';
  function measure(c,name,size,font,tracking=0){
    c.save();c.font=font.replace('@',size*100+'px');
    const w=c.measureText(name).width/100+tracking*name.length;
    c.restore();return w;
  }
  const overlap=(a,b)=>Math.max(0,Math.min(a[2],b[2])-Math.max(a[0],b[0]))*
    Math.max(0,Math.min(a[3],b[3])-Math.max(a[1],b[1]));
  // Lay out typography at 1.43 type units per hex radius.
  const labelScale=1.43;
  const cache=new Map();
  function labels(c,level){
    if(cache.has(level))return cache.get(level);
    const width=Grid.width*labelScale,height=Grid.height*labelScale;
    const sites=BOARD.cities.filter(site=>site[2]>=level).sort((a,b)=>b[2]-a[2])
      .map(([i,name,rank,u,v])=>({i,name,rank,u:(x(i)+u)*labelScale,v:(y(i)+v)*labelScale}));
    const blocks=[], names=[],areas=[];
    const box=(u,v,w,h)=>[u-w/2,v-h/2,u+w/2,v+h/2];
    for(const {u,v,rank} of sites){
      const diam=[.46,1.23,1.69][rank];
      blocks.push(box(u,v,diam,diam));
    }
    // Reserve the middle of each crossing so city labels leave bridges clear.
    for(const [a,b] of Grid.bridges){
      blocks.push(box((x(a)+x(b))*labelScale/2,(y(a)+y(b))*labelScale/2,1,1));
    }
    const obstacles=blocks.length;
    for(const [kind,mapX,mapY,em,rot,title] of BOARD.labels){
      const u=mapX*labelScale,v=mapY*labelScale,size=em*1.86*labelScale;
      if(level===2 && size<6 || level===1 && size<2.55)continue;
      const name=title.toUpperCase(),a=rot*Math.PI/180;
      const font=kind==='sea'?'italic @ Georgia,serif':kind==='region'?'italic bold @ Georgia,serif':serif;
      const tracking=size*(kind==='region'?.11:.16);
      const w=measure(c,name,size,font,tracking);
      let best=Infinity,bounds,px,py;
      for(const shift of [0,-.65,.65,-1.25,1.25,-1.85,1.85,-2.5,2.5,-3,3]){
        const tx=u-shift*Math.sin(a),ty=v+shift*Math.cos(a);
        const boxes=[];
        let score=Math.abs(shift)*.25;
        for(let h=-w/2+.3;h<w/2;h+=.6){
          const b=box(tx+h*Math.cos(a),ty+h*Math.sin(a),.87,size*.87);
          if(b[0]<0||b[1]<0||b[2]>width||b[3]>height)score+=10;
          for(const o of blocks)score+=overlap(b,o)*4;
          boxes.push(b);
        }
        if(score<best){best=score;bounds=boxes;px=tx;py=ty;}
        if(!score)break;
      }
      blocks.push(...bounds);
      areas.push({kind,px,py,w,a,size,name,font,tracking});
    }
    const busy=blocks.slice(0,obstacles);
    for(const {i,name,rank,u,v} of sites){
      const size=level===2?3.05:level===1?(rank===2?2.94:2.38):[.89,1.18,1.6][rank];
      const font=rank===2?serif:sans, w=measure(c,name,size,font);
      const gap=[.36,.77,1.04][rank],dx=w/2+gap,dy=size*.56+gap;
      let best=Infinity,px,py,bounds;
      const choices=[[0,-dy],[0,dy],[dx,0],[-dx,0],[dx,-dy*.7],[-dx,-dy*.7],[dx,dy*.7],[-dx,dy*.7]];
      for(const k of [.25,-.25,.44,-.44])choices.push([w*k,-dy],[w*k,dy]);
      for(const k of [0,.32,-.32])choices.push([w*k,-dy-.68],[w*k,dy+.68]);
      for(const [du,dv] of choices){
        const tx=u+du,ty=v+dv,b=box(tx,ty,w+.18,size*1.07);
        let score=0;
        if(b[0]<-.58||b[1]<-.6||b[2]>width+.36||b[3]>height+.45)score+=1000;
        for(const k of busy)score+=overlap(b,k)*200;
        for(const k of blocks)score+=overlap(b,k)*2;
        if(score<best){best=score;px=tx;py=ty;bounds=b;}
        if(score<.001)break;
      }
      busy.push(bounds);names.push({i,name,rank,size,font,px,py,w,u,v});
    }
    if(level===0){
      const tracks=new Map();
      for(const [i,j,name] of BOARD.rivers){
        if(!tracks.has(name))tracks.set(name,[]);
        tracks.get(name).push([labelScale/2*(x(i)+x(j)),labelScale/2*(y(i)+y(j))]);
      }
      const font='italic bold @ Georgia,serif',size=.91,tracking=.037;
      const reserved=blocks.concat(busy);
      for(const [name,path] of tracks){
        if(path.length<6)continue;
        const w=measure(c,name,size,font,tracking);
        let best=null;
        for(let j=1;j<path.length-1;j++){
          const [u,v]=path[j],dx=path[j+1][0]-path[j-1][0],dy=path[j+1][1]-path[j-1][1];
          if(Math.hypot(dx,dy)<1.8 || Math.hypot(dx,dy)>3.2)continue;
          const a=Math.atan(dy/(dx||.0001));
          for(const side of [-1.02,1.02]){
            const px=u-side*Math.sin(a),py=v+side*Math.cos(a);
            const b=box(px,py,w*Math.cos(a)+.86,w*Math.abs(Math.sin(a))+.86);
            if(b[0]<0||b[1]<0||b[2]>width||b[3]>height||reserved.some(k=>overlap(b,k)))continue;
            const score=Math.abs(a)*.22+Math.abs(.5-j/path.length);
            if(!best||best.score>score)best={kind:'river',px,py,w,a,size,name,font,tracking,b,score};
          }
        }
        if(best){areas.push(best);reserved.push(best.b);}
      }
    }
    const result={areas,names};cache.set(level,result);return result;
  }
  function roadLine(c,p,scale){
    c.strokeStyle='#432619';c.lineWidth=Math.max(.235,scale<4?1.31/scale:2.12/scale);c.stroke(p);
    c.strokeStyle='#ffba36';c.lineWidth=Math.max(.119,scale<4?.48/scale:.98/scale);c.stroke(p);
  }
  let brokenTile;
  function brokenIcon(c,u,v,size){
    if(!brokenTile){
      brokenTile=document.createElement('canvas');
      brokenTile.width=brokenTile.height=96;
      const rgba=new Uint8ClampedArray(HexAPI.memory.buffer,HexAPI.hw_broken_icon(),96*96*4);
      brokenTile.getContext('2d').putImageData(new ImageData(rgba,96,96),0,0);
    }
    c.drawImage(brokenTile,u-size/2,v-size/2,size,size);
  }
  function bridgeIcon(c,u,v,angle,broken=false,scale=1){
    if(broken)return brokenIcon(c,u,v,.78*scale);
    c.save();c.translate(u,v);c.rotate(angle);c.scale(scale,scale);
    c.fillStyle='#fff5d8';c.fillRect(-.296,-.204,.592,.408);
    for(const side of [-1,1]){
      c.save();c.scale(1,side);
      const rail=[-.301,-.247,-.18,-.147,.18,-.147,.301,-.247];
      line(c,rail,'#fff9e7',.158);line(c,rail,'#10232b',.091);c.restore();
    }
    line(c,[-.285,0,.285,0],'#ffba36',.088);
    c.restore();
  }
  function draw(c,box,scale,print=false,units=null,broken=[]){
    const [left,top,right,bottom]=box;
    const firstCol=Math.max(0,Math.floor(left/S)-2),lastCol=Math.min(cols-1,Math.ceil(right/S)+1);
    const firstRow=Math.max(0,Math.floor(top/1.5)-1),lastRow=Math.min(rows-1,Math.ceil(bottom/1.5)+1);
    const level=print||scale>=17?0:scale>=6?1:2;
    const grid=new Path2D(),frontier=new Path2D(),coast=new Path2D(),stream=new Path2D(),roads=new Path2D();
    c.save();c.lineJoin='round';c.lineCap='round';
    for(let r=firstRow;r<=lastRow;r++)for(let q=firstCol;q<=lastCol;q++){
      const i=r*cols+q,u=x(i),v=y(i),t=terrain[i];
      hex(c,u,v,1+.42/scale);c.fillStyle=fills[i];c.fill();
      if((print||scale>=16)&&!water(i)&&t!=='p'&&!Grid.city.has(i)){
        c.save();c.translate(u,v);
        const route=neighbors[i].some(j=>Grid.road(i,j));
        if(route){c.translate(.29,-.36);c.scale(.54,.54);}
        else c.scale(.78,.78);
        glyph(c,t,0,0,i);c.restore();
      }
      for(let k=0;k<3;k++){
        const j=neighbors[i][k];
        if(j===-1)continue;
        const edge=p=>{p.moveTo(u+vx[k],v+vy[k]);p.lineTo(u+vx[k+1],v+vy[k+1]);};
        if(print||scale>=4)edge(grid);
        if(water(i)!==water(j))edge(coast);
        else if(!water(i)){
          if(owners[i]!==owners[j])edge(frontier);
          if(river(i,j))edge(stream);
          if(Grid.road(i,j)){roads.moveTo(u,v);roads.lineTo(x(j),y(j));}
        }
      }
    }
    const stroke=(path,color,w)=>{
      c.strokeStyle=color;c.lineWidth=w;c.stroke(path);
    };
    stroke(grid,'rgba(36,58,51,.39)',Math.max(.022,.56/scale));
    stroke(coast,'#daedcd',.091);stroke(coast,'#285565',Math.max(.055,.83/scale));
    stroke(frontier,'#f8ebc3',.146);stroke(frontier,'#963c28',Math.max(.098,1.52/scale));
    stroke(stream,'#e0efd8',Math.max(.133,1.55/scale));stroke(stream,'#10668e',Math.max(.088,1.16/scale));
    if(print||scale>=4){
      c.setLineDash([.083,.061]);stroke(frontier,'#932d20',.035);c.setLineDash([]);
    }
    roadLine(c,roads,scale);
    for(const [i,j] of Grid.bridges){
      const u=(x(i)+x(j))/2,v=(y(i)+y(j))/2;
      if(u<left-1||v<top-1||u>right+1||v>bottom+1)continue;
      const destroyed=broken.includes(Grid.key(i,j));
      if(!destroyed&&(print||scale>=6))bridgeIcon(c,u,v,Math.atan2(y(j)-y(i),x(j)-x(i)),false,
          print?1.15:Math.max(1.15,10.35/scale));
    }
    const {areas,names}=labels(c,level);
    c.scale(1/labelScale,1/labelScale);
    const [l,t,r,b]=box.map(n=>n*labelScale);
    for(const {kind,px,py,w,a,size,name,font,tracking} of areas){
      if(!print && ((units&&kind!=='sea'&&scale>19)||scale*size/labelScale>59))continue;
      if(px+w<l||px-w>r||py+w<t||py-w>b)continue;
      c.save();c.translate(px,py);c.rotate(a);
      const sea=kind==='sea',area=kind==='country',wet=kind==='river';
      c.globalAlpha=wet?1:sea?.87:area?.77:.81;
      text(c,name,0,0,size,font,wet?'#105476':sea?'#16465d':area?'#574632':'#65482e',
        'center',sea?'#a4cdd1':wet?paper:'#f0e7bf',wet?.12:size*.096,tracking);c.restore();
    }
    for(const {i,name,rank,size,font,px,py,w,u,v} of names){
      if(units?.has(i)||(!print&&scale<2.7))continue;
      if(px-w<r && px+w>l && py+4>t && py-4<b){
        const fontsize=print?size:Math.min(Math.max(size,Math.min(2.15,17.16/scale)),33/scale);
        text(c,name,px,py,fontsize,font,rank===2?'#762b22':'#172c28','center',paper,.21);
      }
      if(u>l-1&&u<r+1&&v>t-1&&v<b+1)marker(c,u,v,rank);
    }
    if(!print && level>0 && scale>=6){
      for(const [i,,rank,du,dv] of BOARD.cities){
        if(rank>=level||units?.has(i))continue;
        const u=(x(i)+du)*labelScale,v=(y(i)+dv)*labelScale;
        if(u>l&&u<r&&v>t&&v<b)disk(c,u,v,rank?.42:.205,rank?red:ink,paper,.098);
      }
    }
    c.restore();
  }
  return {draw,bridgeIcon,brokenIcon,roadLine,labels,hex,glyph,marker,line,disk,text,colors,ink,paper,red,sans,serif};
})();
