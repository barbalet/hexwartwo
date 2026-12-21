// Print artwork. Frame and scale use the same 2.5-mile units as the board.
const Sheet = (() => {
  const {line,text,disk,marker,colors,hex,glyph,ink,red,paper,sans,serif}=Atlas;
  const {width,height,S}=Grid;
  const w=620,h=684,dx=(w-width)/2,dy=5.1;
  function compass(c,u,v){
    c.save();c.translate(u,v);
    for(const r of [1.48,1.37,1.12])disk(c,0,0,r,null,ink,r===1.48?.047:.021);
    for(let k=0;k<64;k++){
      c.rotate(Math.PI/32);
      line(c,[0,1.37,0,k%4?1.28:1.16],ink,.018);
    }
    for(let k=0;k<8;k++){
      c.rotate(Math.PI/4);
      const r=k%2?1.75:1.12;
      line(c,[0,-r,-.22,0,0,0],ink,.023,k===7?red:ink);
      line(c,[0,-r,.22,0,0,0],ink,.023,paper);
    }
    disk(c,0,0,.17,paper,ink,.04);disk(c,0,0,.075,red);
    text(c,'N',0,-2.06,.47,serif,ink);
    c.restore();
  }
  function legend(c){
    c.save();c.translate(0,height+5.35);c.scale(8,8);
    const width=Grid.width/8;
    const rule=(u,v,x,y,l=.029)=>line(c,[u,v,x,y],ink,l);
    const put=(str,u,v,size,font=sans,color=ink,tracking=0)=>text(c,str,u,v,size,font,color,'left','',0,tracking);
    rule(0,0,width,0,.059);rule(0,.12,width,.12);
    put('WORLD WAR II    /    1 SEPTEMBER 1939',.05,.94,.475,sans,red,.073);
    put('Western Europe',-.03,2.63,1.83,serif);
    put('AND NORTH AFRICA',.09,4.34,.83,sans,red,.11);
    put('Regimental scale  /  One regiment per hex',.09,5.7,.505,'@ Arial');
    rule(17,.74,17,6.3);compass(c,19.53,3.67);
    put('5 MILES',21.92,1.66,1.16,serif,red);
    put('CORNER TO CORNER',21.96,2.88,.43,sans,ink,.052);
    put('4.33 mi between centers',21.96,3.78,.45,'@ Arial');
    for(let k=0;k<4;k++){
      c.fillStyle=k%2?paper:ink;c.fillRect(22.16+k*1.25,4.65,1.25,.37);
      c.strokeStyle=ink;c.lineWidth=.033;c.strokeRect(22.16+k*1.25,4.65,1.25,.37);
    }
    for(const [str,u] of [['0',22.16],['50',24.66],['100 mi',27.16]])text(c,str,u,5.62,.4,sans,ink);
    rule(29,.74,29,6.3);
    put('MAP KEY',30.28,1.14,.72,sans,red,.1);rule(35.3,1.12,width,1.12);
    const symbols=['p','f','h','m','a','w','d','l'];
    for(let j=0;j<symbols.length;j++){
      const u=[30.82,37.46,42.57,46.84,53.1,59.48,64.49,69.58][j],v=3,t=symbols[j];
      c.save();c.translate(u,v);c.scale(.68,.68);
      hex(c,0,0);c.fillStyle=colors[t];c.fill();c.strokeStyle=ink;c.lineWidth=.045;c.stroke();
      glyph(c,t,0,0,47);c.restore();
      put(t==='l'?'Lake / sea':Grid.type[t],u+.84,v,.53,'@ Arial');
    }
    const v=5.36;
    ['Capital','Major city','Town / site'].forEach((name,j)=>{
      const u=[30.82,37.24,43.62][j];
      c.save();c.translate(u,v);c.scale(.65,.65);marker(c,0,0,2-j);c.restore();
      put(name,u+.84,v,.53,'@ Arial');
    });
    for(const [j,name] of ['Border','River','Main road','Bridge'].entries()){
      const u=[49.87,55.72,61.48,68.58][j];
      const path=new Path2D();path.moveTo(u,v+.18);path.lineTo(u+.6,v-.18);
      path.lineTo(u+1.2,v+.18);path.lineTo(u+1.8,v-.18);
      if(j===3){
        line(c,[u+.87,v-.49,u+.87,v+.49],'#10668e',.20);
        line(c,[u,v,u+1.74,v],'#432619',.25);line(c,[u,v,u+1.74,v],'#ffba36',.125);
        Atlas.bridgeIcon(c,u+.87,v,0,false,2.16);
      }else if(j===2){
        c.strokeStyle='#472b1d';c.lineWidth=.22;c.stroke(path);
        c.strokeStyle='#ffb633';c.lineWidth=.12;c.stroke(path);
      }else{
        c.strokeStyle=j?'#10668e':red;c.lineWidth=.145;c.stroke(path);
      }
      put(name,u+2.18,v,.53,'@ Arial');
    }
    rule(0,6.74,width,6.74);
    put('349 × 409 HEXES    /    LAMBERT AZIMUTHAL EQUAL-AREA    /    GENERALIZED BORDERS & MAIN ROADS',.04,7.31,.32,sans,ink,.013);
    text(c,'NATURAL EARTH   /   NOAA ETOPO5   /   S. KERN, MODIS–ICDC (2000), CC BY 4.0',width,7.31,.32,sans,ink,'right','',0,.013);
    c.restore();
  }
  function draw(c,scale,ox,oy,pw,ph){
    c.fillStyle=paper;c.fillRect(0,0,pw,ph);
    c.save();c.translate(-ox,-oy);c.scale(scale,scale);
    c.lineJoin='round';c.lineCap='round';c.translate(dx,dy);
    const a=ox/scale-dx,b=oy/scale-dy;
    c.save();c.beginPath();c.rect(-.858,-.987,width+1.716,height+1.974);c.clip();
    Atlas.draw(c,[a,b,a+pw/scale,b+ph/scale],scale,true);
    c.restore();
    c.strokeStyle=ink;c.lineWidth=.105;c.strokeRect(-.858,-.987,width+1.716,height+1.974);
    c.lineWidth=.02;c.strokeRect(-1.07,-1.20,width+2.14,height+2.40);
    for(let i=0;i<Grid.cols;i++){
      const u=i*S;
      for(const side of [-1,1]){
        const v=side<0?-1.11:height+1.11;
        line(c,[u,v,u,v+side*.15],ink,.026);
        text(c,String(i+1).padStart(3,'0'),u,v+side*1.26,.68,sans,ink);
      }
    }
    for(let i=0;i<Grid.rows;i++){
      const v=i*1.5;
      for(const side of [-1,1]){
        const u=side<0?-.99:width+.99;
        line(c,[u,v,u+side*.15,v],ink,.026);
        text(c,String(i+1).padStart(3,'0'),u+side*1.83,v,.84,sans,ink);
      }
    }
    c.lineWidth=.1;c.strokeRect(-dx+.5,-dy+.5,w-1,h-1);
    legend(c);c.restore();
  }
  return {w,h,dx,dy,draw};
})();
