'use strict';
const $=id=>document.getElementById(id);
const map=$('map'), ctx=map.getContext('2d'), base=document.createElement('canvas');
const {x,y,S,width,height,neighbors,river,city,country,ref,type}=Grid;
const {hex,line,disk,text,sans}=Atlas;
const small=matchMedia('(max-width:740px)');
let w,h,dpr,zoom,cx,cy,dirty=true,queued=false,hover=-1,selection=-1;
let state=null,options=null,noticeTimer;
const side=()=>War.scenario(state);
const series=()=>state?.id==='series';
const shipping=()=>state?.id==='convoy';
const west=()=>state?.id==='west';
const labels=['Allies','Axis'];
let command=[-1,0],goalsOpen=false;
const ready=()=>shipping()&&state.sailed?[]:state.units.filter(u=>u.ready);
const canOrder=u=>!!u&&u.ready&&(!west()||command[state.active]===-1);
const automated=()=>west()&&command[state.active]>=0;
const selected=()=>state && War.at(state,selection);
const closePanel=()=>document.body.classList.toggle('closed',small.matches);
const showPanel=()=>document.body.classList.remove('closed');
const saveKey=id=>'hexwar.west.5mi.'+(id==='convoy'?'c2.':'c3.')+id;
function load(id){
  try{return JSON.parse(localStorage.getItem(saveKey(id)));}catch{return null;}
}
function save(){
  if(series()&&battlePreview)return;
  try{const {id,turn,result,commands,digest,origin,battle}=state;localStorage.setItem(saveKey(id),JSON.stringify({id,turn,result,commands,digest,command,origin,battle}));}catch{
    message('Storage unavailable. This game will last until the tab closes.');
  }
}
function message(s){
  clearTimeout(noticeTimer);$('notice').textContent=s;$('notice').hidden=false;
  noticeTimer=setTimeout(()=>$('notice').hidden=true,2800);
}
const points=n=>Number.isInteger(n)?String(n):(n<1?'':String(Math.floor(n)))+'½';
function moveKey(){
  const u=selected(),el=$('moveKey');
  el.hidden=!options?.costs?.size&&!options?.links.length&&!u?.fordLeft;
  if(el.hidden)return;
  if(u.fordLeft){
    el.textContent='Crossing to '+(city.get(u.ford)||ref(u.ford))+' · '+u.fordLeft+' MP remaining';
    return;
  }
  const steps=options.roadSteps.get(hover);
  const route=options.routes.get(hover);
  const cost=options.costs.get(hover);
  const breakdown=cost>u.mp?'<b>'+cost+' MP · '+Math.ceil(cost/u.mp)+' turns</b> · '+(cost-3)+' terrain + 3 river':
    route?'<b>'+points(cost)+' / '+u.mp+' MP</b> · '+steps+' road + '+(route.length-1-steps)+' off-road':
    '<b>'+u.mp+' MP</b> · Up to '+2*u.mp+' road or '+u.mp+' field hexes';
  el.innerHTML=breakdown+'<span><i></i> Road · ½ MP &nbsp; <i></i> Mixed &nbsp; <i></i> Field · 1 MP &nbsp; <i class="ford"></i> River +3</span>'+
    (options.links.length?'<span>✂ Blow bridge &nbsp; · &nbsp; + Repair &nbsp; · &nbsp; One order</span>':'');
}
function bridgeOrder(j){
  const u=selected();
  if(!canOrder(u)||!War.engineer(state,u.id,j))return;
  pause();choose(-1);save();closePanel();message(state.log.at(-1)+' · Undo available');
}
function bridgeButtons(){
  const group=$('bridgeActions');
  group.hidden=!options?.links.length||zoom<26;
  if(group.hidden)return;
  if(group.orders!==options){
    group.orders=options;
    group.replaceChildren();
    for(const j of options.links){
      const repair=War.destroyed(state,selection,j);
      const b=document.createElement('button');
      b.className=repair?'repair':'blow';
      b.textContent=repair?'+':'✂';
      b.title=(repair?'Repair bridge':'Blow bridge')+' over '+river(selection,j)+' toward '+(city.get(j)||ref(j))+' · one order';
      b.setAttribute('aria-label',b.title);
      b.onclick=()=>bridgeOrder(j);
      group.append(b);
    }
  }
  options.links.forEach((j,k)=>{
    const style=group.children[k].style;
    const repair=War.destroyed(state,selection,j);
    const offset=repair?Math.max(23,zoom*.48):0;
    const angle=Math.atan2(y(j)-y(selection),x(j)-x(selection));
    style.left=w/2+((x(selection)+x(j))/2-cx)*zoom+offset*Math.sin(angle)+'px';
    style.top=h/2+((y(selection)+y(j))/2-cy)*zoom-offset*Math.cos(angle)+'px';
  });
}
function choose(i){
  if(state)dirty=true;
  selection=i;
  const u=selected();
  options=canOrder(u)?War.moves(state,u):null;
  updatePanel();draw();readout();
}
let formation=-1,autoTimer=null;
const inFormation=u=>formation<0||u.group===formation;
function pause(){
  clearInterval(autoTimer);autoTimer=null;
  $('runWest').textContent='Run AI';
  $('auto').textContent='Autoplay';$('auto').classList.remove('running');
}
function overview(){
  pause();formation=-1;
  $('watchBar').hidden=$('series').hidden=true;
  const record=load('series');
  $('watchEntry').textContent=War.battles[record?.battle]?'Resume battle '+(record.battle+1)+' →':'Play the series →';
  state=null;selection=-1;options=null;moveKey();
  $('frontJump').hidden=true;
  $('start').hidden=$('jump').hidden=false;$('play').hidden=true;
  $('choices').innerHTML=Object.entries(War.scenarios).sort((a,b)=>Number(b[1].west)-Number(a[1].west)).map(([id,sc])=>{
    const prior=load(id);
    const action=prior?(prior.result?'View result':'Resume turn '+prior.turn):id==='west'?'Full campaign · 1939–45':id==='convoy'?'Plan convoys':'Play as '+sc.home;
    return '<button class="scenario" data-start="'+id+'"><span class="date"><i class="flag '+id+'">'+sc.tag+'</i>'+
      War.date(War.create(id))+'</span><strong>'+sc.title+'</strong><b>'+action+
      '<svg><use href="#arrow"/></svg></b></button>';
  }).join('');
  $('panel').scrollTop=0;showPanel();focusTheatre();
}
function start(id,fresh=false){
  $('reset').hidden=false;
  pause();formation=-1;
  $('watchBar').hidden=$('series').hidden=true;
  $('key').open=false;
  const prior=fresh?null:load(id);
  goalsOpen=false;
  if(id==='west'&&!fresh)command=Array.isArray(prior?.command)&&prior.command.length===2&&prior.command.every(v=>[-1,0,1,2].includes(v))?prior.command:[-1,0];
  ['allied','axis'].forEach((key,side)=>$(key).value=String(command[side]));
  state=prior&&prior.id===id?War.restore({id,commands:prior.commands}):null;
  if(!state || prior.digest!==state.digest)state=War.create(id);
  $('frontJump').hidden=!west();
  $('start').hidden=$('jump').hidden=true;$('play').hidden=false;
  $('panel').scrollTop=0;
  choose(-1);closePanel();focusTheatre();save();
  if(small.matches)message(west()?'Open ☰ for campaign controls.':shipping()?'Open ☰ to dispatch a convoy.':'Tap a blue regiment. Open ☰ for orders.');
}
function shippingPanel(){
  const sc=side(),unit=selected();
  let info='<div class="kicker">'+War.date(state)+'</div><h1>'+sc.title+'</h1>'+
    '<div class="turn"><span class="tag">Day '+state.turn+' / '+sc.turns+'</span><b>'+War.held(state)+' of 3 arrived</b></div>';
  if(state.result)info+='<h1>'+state.result+'</h1><p>'+War.held(state)+' regiments landed in Britain.</p>';
  else info+='<p>Bring three regiments to Britain in ten days. Dispatch one per day via Gibraltar. Longer routes need an early start.</p>';
  info+='<h2>'+state.units[0].formation+'</h2><div class="ports">';
  for(const u of state.units){
    const status=u.dest===null?u.port:u.path.length?'→ '+city.get(u.dest)+' · '+Math.ceil(u.path.length/sc.speed)+'d':'✓ '+city.get(u.dest);
    info+='<button data-select="'+u.id+'" class="'+(unit===u?'active':'')+'">'+(u.id+1)+' · '+u.name+'<small>'+status+'</small></button>';
  }
  info+='</div>';
  if(!state.result){
    if(!state.sailed && unit?.dest===null){
      info+='<h2>Sail from '+unit.port+'</h2><div class="ports">';
      for(const g of state.goals){
        if(state.units.some(u=>u.dest===g.pos))continue;
        const d=options.sailings.get(g.pos);if(!d)continue;
        info+='<button data-embark="'+g.pos+'">To '+g.name+'<small>'+d+' days'+(d+state.turn-1>sc.turns?' · late':'')+' →</small></button>';
      }
      info+='</div>';
    }else info+='<p>'+(state.sailed?'Departure booked. End turn to sail.':ready().length?'Choose a regiment in North Africa.':'All assigned. End turn to sail one day.')+'</p>';
  }
  return info;
}
function campaignPanel(){
  const s=state,active=labels[s.active], air=s.air===0?'Even':labels[s.air>0?0:1]+' +'+Math.abs(s.air);
  let player=s.result?(s.result==='Victory'?'Allied victory':'Axis victory'):active+' orders';
  let html='<div class="kicker">'+War.date(s)+' · '+Math.ceil(s.turn/2)+' / '+side().turns/2+'</div>'+
    '<h1>'+s.phase+'</h1><div class="turn"><span class="tag team'+s.active+'">'+player+'</span><b>'+War.held(s)+' / 20 Allied</b></div>'+
    '<p>'+s.brief+'</p><div class="scoreline"><span>Paris · '+labels[s.goals[0].control]+'</span><span>Germany · '+s.rhine+' / 6</span></div>'+
    '<div class="scoreline"><span>Air · '+air+'</span><span>Reserves · '+s.sides.map(a=>a.reserve).join(' / ')+'</span></div>';
  $('commands').hidden=!!s.result;
  $('runWest').disabled=!automated();
  $('singleWest').disabled=!!autoTimer;
  $('phaseWest').disabled=$('finishWest').disabled=!!autoTimer||command.includes(-1);
  $('handoff').textContent=autoTimer?'Simulating assigned commands…':automated()?'Run AI to play '+active+' or switch to Human.':'Your orders · '+active+'. End side when ready.';
  $('end').textContent='End side';
  $('end').disabled=automated();
  $('simulation').hidden=true;
  if(!s.result&&!automated())html+='<button class="priority" id="priority">Priority · '+(s.sides[s.active].plan?'Air cover':'Supplies')+' ⇄</button>';
  return html;
}
function updatePanel(){
  if(!state)return;
  const sc=side(),u=selected();
  let info='<div class="kicker">'+War.date(state)+'</div><h1>'+sc.title+'</h1>'+
    '<div class="turn"><span class="tag">Turn '+state.turn+' / '+sc.turns+'</span><b>'+War.held(state)+' of '+state.goals.length+' held</b></div>';
  if(state.result){
    info+='<h1>'+state.result+'</h1><p>'+sc.home+' holds '+War.held(state)+' objectives.</p>';
  }else{
    info+='<p>Hold '+(sc.required===1?'Carentan':'at least two objectives')+' through turn '+sc.turns+'. You command '+sc.home+' in blue.</p>';
  }
  info+=state.goals.map(g=>'<button class="objective" data-goal="'+g.pos+'"><b>'+g.name+'</b>'+
    (g.lost?'<span class="lost">'+sc.enemy+'</span>':'<span>'+sc.home+'</span>')+'</button>').join('');
  $('simulation').hidden=$('actions').hidden=!!state.result;
  $('commands').hidden=true;
  $('operational').innerHTML='';
  $('end').disabled=false;
  $('end').textContent='End turn';
  if(series()){
    renderBattle();
    info='';
  }else if(west()){
    $('brief').innerHTML=campaignPanel();
    info='';
  }
  if(!shipping()){
    const groups=[...new Map(state.units.filter(r=>r.hp).map(r=>[r.group,r])).values()];
    if(!groups.some(r=>r.group===formation))formation=-1;
    info+='<h2>Order of battle</h2><select id="formation" aria-label="Focus formation"><option value="-1">All formations</option>'+
      groups.map(r=>'<option value="'+r.group+'" '+(r.group===formation?'selected':'')+'>'+ (r.neutral?'Neutral':r.enemy?sc.enemy:sc.home)+' · '+r.formation+'</option>').join('')+'</select>';
    const head=groups.find(r=>r.group===formation);
    if(head)info+='<div class="formationInfo">'+head.command+' · '+state.units.filter(a=>a.hp&&inFormation(a)).length+' regiments</div>';
    if(head&&Number(head.enemy)===state.active&&!head.neutral&&!automated()&&!state.result)info+='<button class="fitButton" id="groupOrder">Auto-order formation</button>';
  }
  if(west()&&formation>=0)info+='<div class="ports">'+state.units.filter(a=>a.hp&&inFormation(a)).map(a=>'<button data-select="'+a.id+'">'+a.name+'<small>'+a.hp+'/6</small></button>').join('')+'</div>';
  if(!state.result&&!shipping()&&(!series()||!autoTimer)){
    info+='<h2>Orders &nbsp; / &nbsp; '+ready().length+' ready</h2>';
    if(u){
      info+='<div class="unit '+(u.enemy?'enemy':'')+'"><b>'+u.name+' · '+u.type+'</b>'+
        '<small>'+u.command+' / '+u.formation+'</small>'+(u.enemy?sc.enemy:sc.home)+' &nbsp; '+u.hp+'/'+u.max+' strength · '+War.steps(u)+'/3 steps</div>';
      info+='<p>'+(u.fordLeft?'Crossing to '+(city.get(u.ford)||ref(u.ford))+' · '+u.fordLeft+' MP remaining. Continues automatically.':u.neutral?'Neutral until 10 May 1940.':Number(u.enemy)!==state.active?'Other command. Select an active counter.':automated()?'Computer controlled. Switch to Human for manual orders.':u.spent?'Already acted this turn.':
        'Pick a numbered destination or attack an outlined target. Roads cost ½ MP per step.')+'</p>';
      const links=canOrder(u)?War.crossings(state,u):[];
      if(links.length){
        info+='<h2>Bridges · one order</h2><div class="crossings">';
        for(const j of links){
          const direction=['NE','E','SE','SW','W','NW'][neighbors[u.pos].indexOf(j)];
          info+='<button data-cross="'+j+'" title="'+Grid.road(u.pos,j)+'">'+
            (War.destroyed(state,u.pos,j)?'Repair bridge':'✂ Blow bridge')+'<small>'+river(u.pos,j)+' · '+direction+' · '+(city.get(j)||ref(j))+'</small></button>';
        }
        info+='</div>';
      }
    }else info+='<p>'+(automated()?'Change either selector to take command.':ready().length?'Select a '+(state.active?'red':'blue')+' counter to move, attack or manage bridges.':'No orders left. End your turn to continue.')+'</p>';
  }
  if(west()){
    info+='<details id="cities" '+(goalsOpen?'open':'')+'><summary>Campaign objectives</summary><p>Allies need Paris, 14 cities and 3 in Germany by 8 May 1945.</p>'+
      state.goals.map(g=>'<button class="objective" data-goal="'+g.pos+'"><b>'+g.name+'</b><span class="'+(g.lost?'lost':'')+'">'+(labels[g.control]||'Neutral')+'</span></button>').join('')+'</details>';
    $('operational').innerHTML=info;
    $('cities').ontoggle=e=>{if(e.target.isConnected)goalsOpen=e.target.open;};
  }else $('brief').innerHTML=shipping()?shippingPanel():info;
  $('undo').disabled=!state.canUndo;
  $('next').disabled=!ready().length||automated();
  $('reports').innerHTML=state.log.length?'<h2>Field reports</h2>'+state.log.slice(-4).reverse().map(s=>'<p>'+s+'</p>').join(''):'';
}
function resize(){
  dpr=Math.min(window.devicePixelRatio||1,2);
  w=map.clientWidth;h=map.clientHeight;
  base.width=map.width=Math.round(w*dpr);
  base.height=map.height=Math.round(h*dpr);
  if(!zoom)focusTheatre();else view(cx,cy,zoom);
}
const fit=()=>Math.min(w/(width+2),h/(height+2));
function view(u,v,s){
  zoom=Math.max(fit(),Math.min(72,s));
  const limit=(a,span,extent)=>span>extent?extent/2:Math.max(span/2-1,Math.min(extent-span/2+1,a));
  cx=limit(u,w/zoom,width);cy=limit(v,h/zoom,height);
  hover=-1;dirty=true;draw();
  const miles=[2,5,10,20,50,100,200,500,1000].find(a=>a*zoom/BOARD.radiusMiles>=60)||1000;
  $('ruler').textContent=miles+' mi';$('ruler').style.width=miles*zoom/BOARD.radiusMiles+'px';
  readout();
}
function focusTheatre(){
  if(!state){view(324,118,Math.max(7,w/201,h/150));return;}
  if(west()){
    view(352,123,Math.min(w/235,h/175));return;
  }
  if(shipping()){
    const z=Math.min(w/497,h/548);
    view(244,274,z);return;
  }
  const coords=state.goals.concat(state.units.filter(u=>u.hp)).map(u=>u.pos);
  const xs=coords.map(x),ys=coords.map(y);
  const a=Math.min(...xs),b=Math.max(...xs),d=Math.min(...ys),e=Math.max(...ys);
  view((a+b)/2,(d+e)/2,Math.min(60,w/(b-a+6),h/(e-d+6)));
}
function zoomAt(factor,px=w/2,py=h/2){
  const z=Math.min(72,Math.max(fit(),zoom*factor));
  view(cx+(px-w/2)*(1/zoom-1/z),cy+(py-h/2)*(1/zoom-1/z),z);
}
function jump(i,z=55){
  choose(i);closePanel();view(x(i),y(i),z);
}
function transform(c){
  c.setTransform(dpr*zoom,0,0,dpr*zoom,dpr*(w/2-cx*zoom),dpr*(h/2-cy*zoom));
  c.lineJoin='round';c.lineCap='round';
}
function mark(i,fill,stroke,lw){
  hex(ctx,x(i),y(i),.965);
  if(fill){ctx.fillStyle=fill;ctx.fill();}
  ctx.lineWidth=lw;ctx.strokeStyle=stroke;ctx.stroke();
}
function counter(u){
  const c=ctx;
  c.save();c.translate(x(u.pos),y(u.pos));
  if(shipping()&&zoom<14){
    const active=u===selected();
    disk(c,0,0,(active?12:9)/zoom,u.path.length?'#723720':'#124b77',active?'#ffcd54':Atlas.paper,2/zoom);
    text(c,String(u.id+1),0,0,12/zoom,sans,'white');
    c.restore();return;
  }
  if(!inFormation(u))c.globalAlpha=.38;
  if(zoom<9){
    disk(c,0,0,Math.max(1.05,4/zoom),u.neutral?'#73766c':u.enemy?'#ab392e':'#135583',Atlas.paper,.14);c.restore();return;
  }
  if(city.has(u.pos))c.translate(0,-.12);
  if(zoom>=24){
    const col=u.enemy?'#7b2d22':'#12456c';
    c.fillStyle=col;c.fillRect(-.53,-.68,.67,.29);
    text(c,u.badge,-.196,-.539,.24,sans,'#fff5ce');
    if(u.max>6)text(c,u.max===8?'★★':'★',.34,-.56,.24,sans,'#ffc647','center','#252a26',.05);
  }
  c.scale(.73,.73);
  const fill=u.neutral||u.spent&&!shipping()?'#687877':u.enemy?'#9d3827':'#14527c';
  c.fillStyle='#13232166';c.fillRect(-.67,-.47,1.51,1.23);
  c.fillStyle=fill;c.fillRect(-.75,-.62,1.5,1.24);
  c.strokeStyle='#132c29';c.lineWidth=.084;c.strokeRect(-.75,-.62,1.5,1.24);
  c.strokeStyle='#fffae6';c.lineWidth=.046;c.strokeRect(-.69,-.56,1.38,1.12);
  c.translate(-.23,0);c.lineWidth=.065;
  if(u.type==='Armor'){
    c.beginPath();c.ellipse(0,0,.33,.21,0,0,Math.PI*2);c.stroke();
  }else{
    c.strokeRect(-.31,-.21,.62,.42);
    line(c,[-.31,.21,.31,-.21],Atlas.paper,.061);
    if(u.type!=='Cavalry')line(c,[-.31,-.21,.31,.21],Atlas.paper,.061);

  }
  for(let k=0;k<3;k++){
    c.fillStyle=k<War.steps(u)?'#fff7e3':'#172830';c.fillRect(k*.39-.32,.37,.28,.083);
  }
  text(c,String(u.hp),.62,.031,.7,sans,'#fffbea');
  c.restore();
}
function draw(){
  if(queued)return;
  queued=true;
  requestAnimationFrame(()=>{
    queued=false;
    bridgeButtons();
    if(dirty){
      dirty=false;
      const c=base.getContext('2d');
      c.resetTransform();c.fillStyle='#203e40';c.fillRect(0,0,base.width,base.height);
      transform(c);
      const counters=state?new Set([...state.units.filter(u=>u.hp),...state.goals].map(u=>u.pos)):null;
      Atlas.draw(c,[cx-w/(2*zoom),cy-h/(2*zoom),cx+w/(2*zoom),cy+h/(2*zoom)],zoom,false,counters,state?.broken);
    }
    ctx.resetTransform();ctx.drawImage(base,0,0);transform(ctx);
    if(state){
      if(shipping()){
        for(const u of state.units){
          if(!u.path.length)continue;
          ctx.save();ctx.beginPath();ctx.moveTo(x(u.pos),y(u.pos));
          for(const i of u.path)ctx.lineTo(x(i),y(i));
          ctx.setLineDash([6/zoom,5/zoom]);ctx.strokeStyle='#fff9d6';ctx.lineWidth=3.3/zoom;ctx.stroke();
          ctx.strokeStyle='#163d54';ctx.lineWidth=1.64/zoom;ctx.stroke();ctx.restore();
        }
      }
      if(options)for(const i of options.costs.keys()){
        if(options.costs.get(i)>selected().mp)mark(i,'#68458742','#684587',.075);
        else if(options.roadSteps.get(i)===options.routes.get(i).length-1)mark(i,'#ffce6245','#875520',.05);
        else mark(i,'#368cd34d','#1d6791',.053);
      }
      for(const goal of state.goals){
        const i=goal.pos;
        if(west()&&zoom<14){
          disk(ctx,x(i),y(i),7/zoom,goal.control===-1?'#77776d':goal.lost?'#9d3827':'#14527c','#ffda6d',2/zoom);continue;
        }
        if(shipping()&&zoom<14){
          disk(ctx,x(i),y(i),6/zoom,'#d0801a','#fff6d4',1.5/zoom);continue;
        }
        mark(i,'#f7c43536','#6b3a0e',.14);mark(i,null,'#ffcf44',.093);
        if(!War.at(state,i))disk(ctx,x(i),y(i)-.1,.32,goal.lost?'#9d3827':'#14527c','#ffdb6d',.09);
      }
      if(selection<0 && zoom>(west()?5:13))for(const u of state.units){
        const path=u.trail;
        if(path.length<2 || !inFormation(u))continue;
        const edge=u.enemy?'#a43826':'#124f79';
        const points=path.flatMap(i=>[x(i),y(i)]);
        line(ctx,points,Atlas.paper,.125);line(ctx,points,edge,.074);
        const a=path.at(-2),b=path.at(-1);
        ctx.save();ctx.translate((x(a)+x(b))/2,(y(a)+y(b))/2);
        ctx.rotate(Math.atan2(y(b)-y(a),x(b)-x(a)));
        line(ctx,[.19,0,-.125,-.15,-.125,.15],Atlas.paper,.03,edge);ctx.restore();
      }
      if(series())drawBattleCounters();
      else for(const u of state.units)if(u.hp)counter(u);
      if(options)for(const i of options.attacks)mark(i,'#d112151f','#e7371d',.15);
    }
    if(selection>=0){mark(selection,null,'#192f33',Math.max(.21,3.5/zoom));mark(selection,null,'#fffadd',Math.max(.125,2/zoom));}
    if(state&&!shipping()&&zoom>=14){
      // Selection outlines must not obscure the condition of a crossing.
      for(const [a,b] of Grid.bridges){
        const broken=War.destroyed(state,a,b);
        if(broken || (a!==selection && b!==selection))continue;
        Atlas.bridgeIcon(ctx,(x(a)+x(b))/2,(y(a)+y(b))/2,
          Math.atan2(y(b)-y(a),x(b)-x(a)),broken,.89);
      }
    }
    if(state&&zoom>=19){
      // Keep the place name legible even when a unit occupies the city marker.
      const cells=new Set([...state.goals,...state.units.filter(u=>u.hp)].map(g=>g.pos));
      for(const i of cells){
        const name=city.get(i);
        if(!name)continue;
        const goal=state.goals.some(g=>g.pos===i);
        const limit=goal?1.58:1.43;
        ctx.save();ctx.translate(x(i),y(i)+.525);ctx.scale(.01,.01);
        ctx.font='bold 26px Arial';ctx.textAlign='center';ctx.textBaseline='middle';
        const span=Math.min(ctx.measureText(name).width,100*limit);
        ctx.fillStyle=goal?'#ffdc71':'#fff6da';ctx.strokeStyle='#41341f';
        ctx.lineWidth=2.2;ctx.fillRect(-span/2-5,-15,span+10,30);ctx.strokeRect(-span/2-5,-15,span+10,30);
        ctx.fillStyle='#213234';ctx.fillText(name,0,1,100*limit);ctx.restore();
      }
    }
    if(west()&&zoom>=2.6&&zoom<19){
      const placed=[];
      ctx.save();
      ctx.setTransform(dpr,0,0,dpr,0,0);
      ctx.font="bold 11px Arial";ctx.textAlign="center";ctx.textBaseline="middle";
      for(const goal of state.goals){
        const px=w/2+(x(goal.pos)-cx)*zoom,py=h/2+(y(goal.pos)-cy)*zoom-16;
        const width=ctx.measureText(goal.name).width+8;
        if(placed.some(([a,b,w])=>Math.abs(px-a)<(w+width)/2+1&&Math.abs(py-b)<18))continue;
        placed.push([px,py,width]);
        ctx.fillStyle="#fffae8ee";ctx.fillRect(px-width/2,py-8,width,16);
        ctx.fillStyle=goal.control===-1?"#364741":goal.lost?"#932b20":"#164971";
        ctx.fillText(goal.name,px,py);
      }
      ctx.restore();
    }
    if(options?.routes.has(hover)){
      const path=options.routes.get(hover);
      const points=path.flatMap(i=>[x(i),y(i)]);
      const len=Math.hypot(points[2]-points[0],points[3]-points[1]);
      points[0]+=(points[2]-points[0])*.64/len;points[1]+=(points[3]-points[1])*.64/len;
      line(ctx,points,'#fff3bb',.16);line(ctx,points,'#174970',.085);
      for(const j of path.slice(1,-1))disk(ctx,x(j),y(j),.115,'#ffde79','#174970',.044);
    }
    if(options&&zoom>=12){
      for(const [i,d] of options.costs){
        const road=options.roadSteps.get(i),pure=road===options.routes.get(i).length-1;
        const r=Math.max(8.5/zoom,.265);
        disk(ctx,x(i),y(i),r,d>selected().mp?'#684587':pure?'#ffce62':'#164969',pure?'#543809':road?'#ffce62':'#fff6db',road&&!pure?.066:.035);
        text(ctx,points(d),x(i),y(i)+.015,Math.max(10/zoom,.31),sans,pure?'#262514':'#fffdfa');
      }
    }
    if(hover>=0&&hover!==selection&&zoom>6)mark(hover,'#fff9e72b','#2d413f',.065);
    for(const edge of state?.broken||[]){
      const a=Math.floor(edge/Grid.count),b=edge%Grid.count;
      Atlas.brokenIcon(ctx,(x(a)+x(b))/2,(y(a)+y(b))/2,Math.max(zoom>=14?23:14,zoom*.76)/zoom);
    }
  });
}
function readout(){
  moveKey();
  const i=hover<0?selection:hover;
  if(i<0){
    $('readout').textContent=series()?side().operation+'  ·  '+side().mission+'  ·  '+state.log.at(-1):
      state?side().title+'  ·  '+War.date(state)+'  ·  '+(state.result||ready().length+' units ready'):'Drag to pan   ·   Scroll to zoom   ·   Click a hex to inspect';
    return;
  }
  const u=state&&War.at(state,i),waters=[...new Set(neighbors[i].map(j=>river(i,j)).filter(Boolean))];
  let action='';
  if(options?.attacks.has(i))action='Hit for '+Math.min(u.hp,options.damage.get(i))+'  ·  ';
  if(options?.costs.has(i))action='Move cost '+points(options.costs.get(i))+' MP  ·  ';
  const roads=[...new Set(neighbors[i].map(j=>Grid.road(i,j)).filter(Boolean))];
  const bridges=neighbors[i].filter(j=>j>=0&&Grid.bridge(i,j)).map(j=>
    (state&&War.destroyed(state,i,j)?'Destroyed bridge':'Bridge')+' over '+river(i,j)+' → '+(city.get(j)||ref(j)));
  const parts=[u&&u.name+' ('+u.hp+')',city.get(i),country(i),type[BOARD.terrain[i]],ref(i),...bridges,...waters,roads.length?'Roads  '+roads.join(' / '):''];
  $('readout').textContent=action+parts.filter(Boolean).join('   ·   ');
}
function clickTile(i){
  pause();
  if(i<0)return;
  if(shipping()&&War.at(state,i)&&small.matches)showPanel();
  if(options&&(options.attacks.has(i)||options.costs.has(i))){
    const id=selected().id;
    War.order(state,id,i);choose(-1);save();
    if(state.units[id].fordLeft)message('River crossing started · '+state.units[id].fordLeft+' MP remaining');
    else if(small.matches)message(ready().length+' ready · ☰ for End turn');
  }else{
    choose(i===selection?-1:i);
    if(options?.links.length&&zoom<44)view(x(i),y(i),small.matches?54:44);
    else if((!state||options?.costs.size)&&zoom<22)view(x(i),y(i),Math.max(24,Math.min(42,w/24,h/22)));
  }
  readout();
}
const pointers=new Map();
let moved=false,lastSpan=0;
const span=()=>{const [a,b]=[...pointers.values()];return Math.hypot(a[0]-b[0],a[1]-b[1]);};
const pick=(a,b)=>Grid.pick(cx+(a-w/2)/zoom,cy+(b-h/2)/zoom);
map.onpointerdown=e=>{
  if(e.button!==0)return;
  if(small.matches&&!document.body.classList.contains('closed')){closePanel();return;}
  map.setPointerCapture(e.pointerId);
  if(!pointers.size)moved=false;
  pointers.set(e.pointerId,[e.offsetX,e.offsetY]);
  if(pointers.size===2){lastSpan=span();moved=true;}
};
map.onpointermove=e=>{
  const a=e.offsetX,b=e.offsetY,p=pointers.get(e.pointerId);
  if(!p){
    const i=pick(a,b);
    if(hover!==i){hover=i;readout();draw();}
    return;
  }
  const dx=a-p[0],dy=b-p[1];
  if(!moved&&Math.hypot(dx,dy)<4)return;
  moved=true;pointers.set(e.pointerId,[a,b]);
  if(pointers.size===2){
    const [first,last]=[...pointers.values()],d=span();
    if(lastSpan>0)zoomAt(d/lastSpan,(first[0]+last[0])/2,(first[1]+last[1])/2);
    lastSpan=d;
  }else view(cx-dx/zoom,cy-dy/zoom,zoom);
};
map.onpointerup=e=>{
  if(pointers.delete(e.pointerId)&&!moved)clickTile(pick(e.offsetX,e.offsetY));
};
map.onpointercancel=e=>pointers.delete(e.pointerId);
map.onpointerleave=()=>{hover=-1;readout();draw();};
map.addEventListener('wheel',e=>{
  e.preventDefault();zoomAt(Math.exp(-Math.max(-200,Math.min(200,e.deltaY))*.002),e.offsetX,e.offsetY);
},{passive:false});
window.onkeydown=e=>{
  if(e.target===$('search')||$('manual').open||e.target.tagName==='SELECT')return;
  if(series()&&e.code==='Space'&&e.target.tagName!=='BUTTON'){e.preventDefault();toggleBattles();return;}
  if(e.key==='Escape')choose(-1);
  if(e.key==='+'||e.key==='=')zoomAt(1.4);
  if(e.key==='-')zoomAt(1/1.4);
  if(e.key.toLowerCase()==='f')focusTheatre();
  const step={ArrowUp:[0,-1],ArrowDown:[0,1],ArrowLeft:[-1,0],ArrowRight:[1,0]}[e.key];
  if(step){view(cx+step[0]*95/zoom,cy+step[1]*95/zoom,zoom);e.preventDefault();}
};
$('plus').onclick=()=>zoomAt(1.5);
$('minus').onclick=()=>zoomAt(1/1.5);
$('focus').onclick=focusTheatre;
$('sheet').onclick=$('all').onclick=()=>{closePanel();view(width/2,height/2,fit());};
$('home').onclick=$('back').onclick=overview;
$('help').onclick=()=>{pause();if(state)updatePanel();$('manual').showModal();};
$('toggle').onclick=()=>document.body.classList.toggle('closed');
$('choices').onclick=e=>{
  const id=e.target.closest('button')?.dataset.start;
  if(id)start(id);
};
$('operational').onchange=$('brief').onchange=e=>{
  if(e.target.id!=='formation')return;
  pause();formation=Number(e.target.value);
  const units=state.units.filter(u=>u.hp&&inFormation(u));
  choose(formation<0?-1:units[0].pos);
  if(formation<0){focusTheatre();return;}
  const a=units.map(u=>x(u.pos)),b=units.map(u=>y(u.pos));
  const mid=t=>(Math.max(...t)+Math.min(...t))/2;
  const span=t=>Math.max(...t)-Math.min(...t)+6;
  view(mid(a),mid(b),Math.min(59,w/span(a),h/span(b)));
};
$('operational').onclick=$('brief').onclick=e=>{
  pause();
  const button=e.target.closest('button');
  if(!button)return;
  if(button.id==='priority'){
    if(War.plan(state,1-state.sides[state.active].plan)){choose(-1);save();}
    else message('One priority change per side. Undo to revise.');
    return;
  }
  if(button.id==='groupOrder'){
    if(War.groupOrder(state,formation)){choose(-1);save();}
    else message('No useful moves or attacks for this formation.');
    return;
  }
  if(button.hasAttribute('data-select')){
    const u=state.units[Number(button.dataset.select)];
    if(west())jump(u.pos,42);else{choose(u.pos);focusTheatre();}return;
  }
  if(button.hasAttribute('data-cross'))return bridgeOrder(Number(button.dataset.cross));
  if(button.hasAttribute('data-embark')){
    const u=selected();
    if(!u)return;
    const ok=War.dispatch(state,u.id,Number(button.dataset.embark));
    if(ok){choose(-1);save();closePanel();message(state.log.at(-1));}
    return;
  }
  const goal=e.target.closest('button')?.dataset.goal;
  if(goal)jump(Number(goal),Math.max(zoom,52));
};
$('frontJump').onclick=e=>{
  const city=e.target.dataset.front;
  if(!city)return;
  if(city==='front'){focusTheatre();return;}
  const i=War.site(city);
  view(x(i),y(i),city==='Marseille'?10:city==='Saarbrücken'?25:16);
};
$('jump').onclick=e=>{
  if(e.target.dataset.place)jump(War.site(e.target.dataset.place),e.target.dataset.place==='Algiers'?13:24);
};
$('next').onclick=()=>{
  pause();const group=ready().filter(inFormation);
  if(!group.length)formation=-1;
  const units=ready().filter(inFormation),u=units[(units.indexOf(selected())+1)%units.length];
  if(u){if(shipping())choose(u.pos);else jump(u.pos,Math.max(zoom,west()?Math.min(37,w/23,h/21):48));}
};
$('undo').onclick=()=>{pause();if(War.undo(state)){choose(-1);save();}};
function advanceTurn(automatic){
  if(!state||state.result)return;
  if(automatic)War.auto(state,Number($('policy').value));else War.end(state);choose(-1);focusTheatre();save();
  if(state.result){pause();showPanel();$('panel').scrollTop=0;message(state.result+' · '+War.held(state)+(shipping()?' arrived':' cities held'));}
  else{if(!autoTimer)closePanel();message('Turn '+state.turn+' · '+War.date(state));}
};
// A campaign action consumes one command's turn. The next human always
// receives control before any of their units can be played automatically.
function westStep(auto,continueAI=false){
  if(state.result)return;
  if(auto)War.auto(state,Math.max(0,command[state.active]));else War.end(state);
  formation=-1;
  if(state.result||!automated())pause();
  choose(-1);save();
  if(state.result){showPanel();$('panel').scrollTop=0;}
  else if(continueAI&&automated()&&!autoTimer)runWest();
}
function runWest(){
  if(autoTimer){pause();updatePanel();return;}
  if(!automated()||state.result)return;
  $('runWest').textContent='Pause';
  autoTimer=setInterval(()=>westStep(true),300);
  updatePanel();
}
['allied','axis'].forEach((id,i)=>{
  $(id).innerHTML=['Human','Balanced AI','Hold AI','No orders'].map((name,j)=>'<option value="'+(j-1)+'">'+name+'</option>').join('');
  $(id).onchange=e=>{pause();command[i]=Number(e.target.value);choose(-1);save();};
});
$('runWest').onclick=runWest;
$('singleWest').onclick=()=>westStep(true);
function fastWest(finish){
  if(command.includes(-1))return;
  pause();
  const phase=state.phase;
  $('runWest').textContent='Pause';
  autoTimer=setInterval(()=>{
    for(let n=0;n<14;n++){
      War.auto(state,command[state.active]);
      if(state.result||(!finish&&state.phase!==phase)){pause();break;}
    }
    formation=-1;choose(-1);save();
    if(state.result){showPanel();$('panel').scrollTop=0;}
  },45);
  updatePanel();
}
$('phaseWest').onclick=()=>fastWest(false);
$('finishWest').onclick=()=>fastWest(true);
$('end').onclick=()=>{pause();if(series())battleStep(false);else if(west())westStep(false,true);else advanceTurn(false);};
$('step').onclick=()=>{pause();advanceTurn(true);};
$('auto').onclick=()=>{
  if(autoTimer){pause();return;}
  $('auto').classList.add('running');$('auto').textContent='Pause';
  autoTimer=setInterval(()=>advanceTurn(true),1100);
};
$('reset').onclick=()=>{
  pause();
  if(state.result||confirm('Restart this campaign and clear its saved orders?'))start(state.id,true);
};
const clean=s=>s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/ł/g,'l').trim();
const search=$('search'),results=$('results');
search.oninput=()=>{
  const q=clean(search.value);
  results.hidden=!q;
  if(!q)return;
  const hits=BOARD.cities.filter(([,name])=>clean(name).includes(q)).sort((a,b)=>
    clean(a[1]).indexOf(q)-clean(b[1]).indexOf(q)||b[2]-a[2]).slice(0,7);
  results.innerHTML=hits.map(([i,name])=>'<button data-i="'+i+'">'+name+'<small>'+country(i)+'</small></button>').join('')||'<div>No sites found</div>';
};
results.onclick=e=>{
  const item=e.target.closest('button');
  if(!item)return;
  search.value='';results.hidden=true;jump(Number(item.dataset.i),61);map.focus();
};
search.onkeydown=e=>{
  if(e.key==='Enter')results.querySelector('button')?.click();
  if(e.key==='Escape'){search.value='';results.hidden=true;search.blur();}
};
document.addEventListener('pointerdown',e=>{if(!e.target.closest('.search'))results.hidden=true;});
search.onfocus=search.oninput;
drawMapKey($('legend'));resize();overview();
$('key').open=!small.matches;
map.addEventListener('pointerdown',()=>{if(small.matches)$('key').open=false;});
new ResizeObserver(resize).observe(map);
