// WebAssembly viewer. C owns every order, casualty, deployment and result.
'use strict';
const spanSize=War.operationSize,totalBattles=War.battles.length;
const battleNumber=n=>String(n+1).padStart(3,'0');
const battleTitle=sc=>battleNumber(sc.n)+' · '+sc.title+' / '+sc.mission;
const finalBattle=()=>state.battle===totalBattles-1&&!!state.result;
const battleDelay=()=>Number($('pace').value);
let displayedCampaign=-1,battlePreview=false,actionFilm=null;
const reducedMotion=matchMedia('(prefers-reduced-motion: reduce)');
const plural=(n,name)=>n+' '+name+(n===1?'':'s');
for(const sc of War.battles){
  if(sc.n%spanSize===0)$('operation').add(new Option((1+sc.n/spanSize)+'. '+sc.operation,sc.n));
}
function showBattle(s,play){
  pause();
  actionFilm=null;
  if(!s){message('Cannot load battle.');return;}
  state=s;formation=-1;
  $('frontJump').hidden=$('start').hidden=$('jump').hidden=$('reset').hidden=true;
  $('play').hidden=$('series').hidden=$('watchBar').hidden=false;
  $('key').open=false;
  $('panel').scrollTop=0;
  choose(-1);focusTheatre();closePanel();save();
  if(play&&!finalBattle())toggleBattles();
}
function openBattles(){
  battlePreview=false;
  const saved=load('series');
  const prior=saved?.id==='series'?War.restore(saved):null;
  showBattle(prior||War.battle(0),true);
}
function renderBattle(){
  const n=state.battle,sc=side(),base=n-n%spanSize;
  if(base!==displayedCampaign){
    displayedCampaign=base;
    $('engagement').replaceChildren();
    for(const b of War.battles.slice(base,base+spanSize))
      $('engagement').add(new Option(battleTitle(b),b.n));
  }
  $('operation').value=base;
  $('engagement').value=n;
  const winner=state.result==='Victory'?0:1,finished=!!state.result;
  const round=Math.ceil(state.turn/2),first=state.active^((state.turn-1)%2);
  const next=finished?labels[winner]+' won':labels[state.active]+' to act';
  const title=autoTimer?'Pause':finalBattle()?'Watch again':'Watch';
  $('battleIndex').textContent=(battlePreview?'Preview ':'Battle ')+(n+1)+' / '+totalBattles+'  ·  '+sc.period;
  $('watchNow').textContent=(n+1)+' / '+totalBattles+'   '+sc.title+' · '+next;
  $('runBattles').textContent=$('quickPause').textContent=title;
  $('runBattles').classList.toggle('running',!!autoTimer);
  $('battleStep').disabled=finished;
  $('nextBattle').disabled=finalBattle();
  $('end').textContent='End side';
  $('simulation').hidden=$('reset').hidden=true;
  $('actions').hidden=finished||!!autoTimer;
  let result='';
  if(finished){
    const count=state.units.filter(u=>u.hp).length;
    const campaignEnd=(n+1)%spanSize===0;
    const score=state.wins[0]-state.wins[1];
    result='<div class="outcome">'+(campaignEnd?(score===0?'Campaign drawn':labels[score<0?1:0]+' win campaign'):
      count+' surviving regiments')+(finalBattle()?' · Series complete':'')+'</div>';
  }
  $('battleStatus').innerHTML='<div class="turn"><span class="tag">'+next+'</span><b>Round '+round+' / '+sc.turns/2+
    '</b></div><p><b>'+labels[first]+' attack.</b> '+sc.objective+'</p>'+result;
  const teams=state.sides.map((s,i)=>'<div><b>'+labels[i]+'</b><strong>'+s.strength+'</strong> strength'+
    '<small>'+plural(state.attacks[i],'attack')+' · '+plural(state.wins[i],'win')+'</small></div>').join('');
  $('battleStats').innerHTML='<div class="battleTeams">'+teams+'</div>'+
    '<div class="battleRecord">In campaign '+(n%spanSize+1)+' / '+spanSize+' · '+plural(state.units.filter(u=>u.hp&&u.max>6).length,'veteran')+'</div>'+
    state.goals.map(g=>'<button class="objective" data-goal="'+g.pos+'"><b>'+g.name+'</b><span class="'+
      (g.lost?'lost':'')+'">'+labels[g.control]+'</span></button>').join('');
  $('service').innerHTML=state.units.map(u=>'<button data-slot="'+u.id+'" '+(u.hp?'':'disabled')+'>'+
    '<span class="'+(u.enemy?'axis':'')+'">'+(u.max>6?'★ ':'')+u.name+'</span>'+
    '<small>'+(u.hp?u.hp+'/'+u.max+' · '+u.survived+' prior':'Lost')+'</small></button>').join('')+
    '<p>Survive 2 or 4 battles for +1 maximum strength each time. Recover up to 2 per battle. Lost units are replaced.</p>';
}
function queueBattle(){
  if(finalBattle()){pause();updatePanel();return;}
  // Leave the outcome and new deployment visible, even at fast speeds.
  const ms=state.result?Math.max(620,battleDelay()*2.4):state.turn===1?Math.max(350,battleDelay()*1.5):battleDelay();
  autoTimer=setTimeout(()=>{
    if(state.result)advanceBattle();
    else battleStep(true);
    queueBattle();
  },ms);
}
function toggleBattles(){
  if(autoTimer){pause();updatePanel();return;}
  if(finalBattle()){showBattle(War.battle(0),true);return;}
  formation=-1;queueBattle();choose(-1);
}
function battleStep(auto){
  if(!state.result){
    const old=state.units;
    if(auto)War.auto(state);else War.end(state);
    if(auto&&!reducedMotion.matches){
      actionFilm={old,units:state.units,start:performance.now(),duration:Math.min(870,battleDelay()*.88)};
    }
    formation=-1;choose(-1);save();
  }
}
// Interpolate only the paths actually taken by the engine. A failed attack
// has a trail to its target, but the attacking counter stays on its own hex.
function drawBattleCounters(){
  const film=actionFilm;
  if(!film||film.units!==state.units||selection>=0){
    for(const u of state.units)if(u.hp)counter(u);
    return;
  }
  const t=Math.min(1,(performance.now()-film.start)/film.duration);
  const hits=[];
  for(const u of state.units){
    const old=film.old[u.id],route=u.trail;
    if(u.hp<old.hp)hits.push([old.pos,old.hp-u.hp]);
    if(!u.hp)continue;
    ctx.save();
    if(u.pos!==old.pos&&route.length>1&&route[0]===old.pos&&route.at(-1)===u.pos){
      const d=Math.min(1,t*1.7)*(route.length-1),k=Math.min(route.length-2,Math.floor(d));
      const f=(1-Math.cos((d-k)*Math.PI))/2,a=route[k],b=route[k+1];
      ctx.translate(x(a)+(x(b)-x(a))*f-x(u.pos),y(a)+(y(b)-y(a))*f-y(u.pos));
    }
    counter(u);ctx.restore();
  }
  for(const [pos,loss] of hits){
    ctx.save();ctx.globalAlpha=Math.min(1,(1-t)*4);
    const r=Math.max(.235,9/zoom),px=x(pos)+.43,py=y(pos)-.45-t*.46;
    disk(ctx,px,py,r,'#822619','#fff1c5',.033);
    text(ctx,'−'+loss,px,py,r*1.08,sans,'white');ctx.restore();
  }
  if(t<1)draw();else actionFilm=null;
}
function advanceBattle(){
  if(!War.nextBattle(state))return;
  formation=-1;choose(-1);focusTheatre();save();
}
$('watchBattles').onclick=openBattles;
$('runBattles').onclick=$('quickPause').onclick=toggleBattles;
$('battleStep').onclick=()=>{pause();battleStep(true);};
$('operation').onchange=$('engagement').onchange=e=>showBattle(War.battle(Number(e.target.value)),!!autoTimer);
$('replayBattle').onclick=()=>showBattle(War.replayBattle(state),!!autoTimer);
$('nextBattle').onclick=()=>{
  const playing=!!autoTimer;
  pause();
  while(!state.result)if(!War.auto(state))throw Error('Battle could not advance');
  if(finalBattle()){choose(-1);save();return;}
  advanceBattle();
  if(playing)toggleBattles();
};
$('battleStats').onclick=e=>{
  const pos=e.target.closest('[data-goal]')?.dataset.goal;
  if(pos!==undefined){pause();jump(Number(pos),52);}
};
$('service').onclick=e=>{
  const id=e.target.closest('[data-slot]')?.dataset.slot;
  if(id!==undefined){pause();jump(state.units[id].pos,52);}
};
function openBattleLink(){
  const match=location.hash.match(/^#battle=(\d+)$/);
  if(match&&War.battles[Number(match[1])-1]){
    battlePreview=true;
    showBattle(War.battle(Number(match[1])-1),true);
  }else if(document.body.hasAttribute('data-watch')||location.hash==='#watch')openBattles();
}
window.addEventListener('hashchange',openBattleLink);
openBattleLink();
