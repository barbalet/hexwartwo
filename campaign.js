// JS adapts the shared C engine's WebAssembly ABI for the map and panels.
// Saves contain only accepted commands. Replaying also rebuilds undo history.
const War = (() => {
  const c=HexAPI;
  const g=c.hw_create(), bytes=new Uint8Array(c.memory.buffer);
  const read=new TextDecoder();
  const str=p=>p?read.decode(bytes.subarray(p,bytes.indexOf(0,p))):'';
  const ints=(p,n)=>new Int32Array(c.memory.buffer,p,n);
  const site=name=>BOARD.cities.find(t=>t[1]===name)[0];
  const at=(s,i)=>s.units.find(u=>u.hp&&u.pos===i);
  const held=s=>s.goals.filter(a=>a.control===0).length;
  const steps=u=>Math.min(3,Math.ceil(u.hp/2));
  const destroyed=(s,a,b)=>s.broken.includes(Grid.key(a,b));
  const scenarios={};
  if(c.hw_columns()!==Grid.cols || c.hw_rows()!==Grid.rows)throw Error('Rebuild HexCore for this board.');
  for(let n=0;n<c.hw_scenarios();n++){
    c.hw_start(g,n);
    const id=str(c.hw_id(n)),home=str(c.hw_side(n,0)),speed=c.hw_speed(n);
    const goals=Array.from({length:c.hw_goal_count(g)},(_,i)=>Grid.city.get(c.hw_goal(g,i)));
    const ports=speed?Array.from({length:c.hw_count(g)},(_,i)=>Grid.city.get(ints(c.hw_unit(g,i),9)[0])):[];
    scenarios[id]={n,title:str(c.hw_title(n)),start:str(c.hw_date(n)),turns:c.hw_limit(n),
      west:!!c.hw_campaign(n),tag:c.hw_campaign(n)?'WF':home==='Germany'?'DE':'US',home,enemy:str(c.hw_side(n,1)),speed,goals,ports,
      required:c.hw_required(n)};
  }
  const operationSize=c.hw_operation_size();
  const battles=Array.from({length:c.hw_battles()},(_,n)=>({
    n,operation:str(c.hw_operation(n)),period:str(c.hw_period(n)),title:str(c.hw_location(n)),
    mission:str(c.hw_mission(n)),objective:str(c.hw_objective(n)),turns:c.hw_battle_limit(n),
    home:'Allies',enemy:'Axis',ports:[]
  }));
  const scenario=s=>s.id==='series'?battles[s.battle]:scenarios[s.id];
  let current=null;
  const date=s=>s.id==='series'?scenario(s).period:new Date(s.calendar? Date.UTC(Math.floor(s.calendar/10000),Math.floor(s.calendar/100)%100-1,s.calendar%100):
    Date.parse(scenarios[s.id].start+'T00:00:00Z')+(s.turn-1)*86400000)
    .toLocaleDateString('en-GB',{timeZone:'UTC',day:'numeric',month:'short',year:'numeric'});
  function snapshot(s){
    const linked=s.id==='series';
    if(linked){
      s.battle=c.hw_battle(g);
      s.wins=[0,1].map(i=>c.hw_battle_wins(g,i));
      s.attacks=[0,1].map(i=>c.hw_battle_attacks(g,i));
      s.captures=c.hw_battle_captures(g);
    }
    const sc=scenario(s);
    s.turn=c.hw_turn(g);
    s.calendar=c.hw_calendar(g);
    s.active=c.hw_active(g);
    s.phase=str(c.hw_phase(g));
    s.brief=str(c.hw_brief(g));
    s.air=c.hw_air(g);
    s.fallen=!!c.hw_fallen(g);
    s.rhine=c.hw_rhine(g);
    s.sides=[0,1].map(side=>({plan:c.hw_plan(g,side),reserve:c.hw_reserve(g,side),strength:c.hw_strength(g,side)}));
    s.canUndo=!!c.hw_can_undo(g);
    s.result=['Defeat','','Victory'][c.hw_result(g)+1];
    s.sailed=!!c.hw_sailed(g);
    s.goals=Array.from({length:c.hw_goal_count(g)},(_,i)=>{
      const pos=c.hw_goal(g,i);
      return {name:Grid.city.get(pos)||Grid.ref(pos),pos,control:c.hw_control(g,i),lost:!!c.hw_lost(g,i)};
    });
    s.units=Array.from({length:c.hw_count(g)},(_,id)=>{
      const [pos,hp,spent,enemy,role,group,target,dest,left,ford,fordLeft]=ints(c.hw_unit(g,id),11);
      return {id,name:str(c.hw_name(g,id)),type:str(c.hw_role_name(role)),pos,hp,spent:!!spent,
        neutral:!!c.hw_neutral(g,id),ready:!!c.hw_commandable(g,id),enemy:!!enemy,max:c.hw_max_strength(g,id),
        survived:c.hw_survived(g,id),lineage:c.hw_lineage(g,id),group,formation:str(c.hw_group_name(group)),command:str(c.hw_command(group)),
        badge:str(c.hw_badge(group)),target,dest:dest<0?null:dest,port:sc.ports[id],ford,fordLeft,
        mp:c.hw_allowance(g,id),trail:Array.from({length:7},(_,k)=>c.hw_trail(g,id,k)).filter(q=>q>=0),
        path:Array.from({length:left},(_,k)=>c.hw_leg(g,id,k))};
    });
    s.broken=Grid.bridges.filter(([i,j])=>c.hw_broken(g,i,j)).map(([i,j])=>Grid.key(i,j));
    s.log=Array.from({length:c.hw_report_count(g)},(_,i)=>str(c.hw_report(g,i)));
    s.digest=c.hw_digest(g)>>>0;
    current=s;
    return s;
  }
  function restore(s){
    if(!s||!Array.isArray(s.commands)||s.commands.length>90000)return null;
    current=null;
    if(s.id==='series'){
      if(!Number.isInteger(s.origin)||!battles[s.origin]||!c.hw_battle_seek(g,s.origin))return null;
    }else if(!Object.hasOwn(scenarios,s.id)||!c.hw_start(g,scenarios[s.id].n))return null;
    for(const cmd of s.commands){
      if(!Array.isArray(cmd)||cmd.length!==3||!cmd.every(Number.isInteger)||!c.hw_apply(g,...cmd))return null;
    }
    if(!c.hw_validate(g)||(s.digest!==undefined&&s.digest!==(c.hw_digest(g)>>>0)))return null;
    return snapshot(s);
  }
  function sync(s){
    if(current!==s&&!restore(s))throw Error('Invalid order history');
  }
  const create=id=>restore({id,commands:[]});
  const battle=origin=>restore({id:'series',origin,commands:[]});
  function nextBattle(s){
    if(s.id!=='series'||!apply(s,9))return false;
    if(s.battle%operationSize===0){s.origin=s.battle;s.commands=[];}
    return true;
  }
  function replayBattle(s){
    const last=s.commands.findLastIndex(cmd=>cmd[0]===9);
    return restore({id:'series',origin:s.origin,commands:s.commands.slice(0,last+1)});
  }
  function apply(s,k,i=0,p=0){
    sync(s);
    if(!c.hw_apply(g,k,i,p))return false;
    s.commands.push([k,i,p]);snapshot(s);return true;
  }
  function moves(s,u){
    const costs=new Map(),attacks=new Set(),routes=new Map(),roadSteps=new Map(),links=[],damage=new Map(),sailings=new Map();
    sync(s);
    const n=u?c.hw_orders(g,u.id):0;
    for(let j=0;j<n;j++){
      const [kind,p,value,a,b,d,e,f,road]=ints(c.hw_option(g,j),9);
      if(kind===1){costs.set(p,value/2);roadSteps.set(p,road);routes.set(p,[u.pos,a,b,d,e,f,p].filter(v=>v>=0));}
      if(kind===2){attacks.add(p);damage.set(p,value);}
      if(kind===3)links.push(p);
      if(kind===4)sailings.set(p,value);
    }
    return {costs,attacks,routes,roadSteps,links,damage,sailings};
  }
  function undo(s){
    sync(s);
    if(!c.hw_undo(g))return false;
    s.commands.pop();
    snapshot(s);
    return true;
  }
  const crossings=(s,u)=>moves(s,u).links;
  const damage=(s,u,v)=>moves(s,u).damage.get(v.pos)||0;
  const order=(s,i,p)=>apply(s,at(s,p)?2:1,i,p);
  const engineer=(s,i,p)=>apply(s,3,i,p);
  const dispatch=(s,i,p)=>apply(s,4,i,p);
  const plan=(s,choice)=>apply(s,8,choice);
  const groupOrder=(s,group)=>apply(s,7,group);
  const end=s=>apply(s,5);
  const auto=(s,policy=0)=>apply(s,6,policy);
  function voyage(from,to){
    const old=current;
    const s=create('convoy'),unit=s.units.find(u=>u.pos===from);
    if(!unit||!dispatch(s,unit.id,to))throw Error('Unknown voyage');
    const path=s.units[unit.id].path;
    if(old)restore(old);
    return path;
  }
  return {scenarios,scenario,battles,battle,nextBattle,replayBattle,operationSize,create,restore,site,at,date,held,steps,moves,damage,order,engineer,crossings,
    destroyed,dispatch,end,auto,voyage,groupOrder,undo,plan};
})();
