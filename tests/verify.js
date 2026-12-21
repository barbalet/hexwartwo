// Run with node tests/verify.js. All files load as classic browser scripts.
const vm = require('node:vm');
const fs = require('node:fs');
const assert = require('node:assert/strict');
const {BOARD, Grid, War} = vm.runInNewContext(
  ['core-wasm.js','board.js','grid.js','campaign.js'].map(name=>fs.readFileSync(name, 'utf8')).join('\n')+
  '\n;({BOARD, Grid, War})', {atob,TextDecoder}
);

assert.equal(BOARD.radiusMiles*2,5);
assert.equal(BOARD.terrain.length,Grid.count);
assert.equal(BOARD.owners.length,Grid.count);
for(let i=0;i<Grid.count;i++){
  assert.equal(Grid.pick(Grid.x(i),Grid.y(i)),i);
  assert.ok(Grid.country(i));
  assert.ok(Grid.type[BOARD.terrain[i]]);
  for(const j of Grid.neighbors[i]){
    if(j<0)continue;
    assert.ok(Grid.neighbors[j].includes(i));
    const length=Math.hypot(Grid.x(i)-Grid.x(j),Grid.y(i)-Grid.y(j))*BOARD.radiusMiles;
    assert.ok(Math.abs(length-2.5*Math.sqrt(3))<1e-9);
  }
}
const seen=new Set();
for(const [i,name,rank,du,dv] of BOARD.cities){
  assert.ok(!seen.has(name),name);
  seen.add(name);
  assert.ok(!Grid.water(i),name);
  assert.equal(Grid.pick(Grid.x(i)+du,Grid.y(i)+dv),i);
  assert.ok(rank>=0 && rank<=2);
}
for(const [site,owner] of Object.entries({
  Dublin:'Ireland',London:'United Kingdom',Berlin:'Germany',Paris:'France',
  'Saarbrücken':'Germany',Strasbourg:'France',Brussels:'Belgium',
  Amsterdam:'Netherlands',Luxembourg:'Luxembourg',Rome:'Italy',
  Casablanca:'French Morocco',Algiers:'French Algeria',Tunis:'Tunisia (French protectorate)',
  Tripoli:'Italian Libya',Gibraltar:'Gibraltar (UK)'
}))assert.equal(Grid.country(War.site(site)),owner,site);
for(const [a,b,name] of [...BOARD.rivers,...BOARD.roads]){
  assert.ok(Grid.neighbors[a].includes(b),name);
  assert.ok(!Grid.water(a)&&!Grid.water(b),name);
}
for(const [a,b,name] of BOARD.roads)assert.equal(Grid.road(b,a),name);
for(const [a,b,name] of BOARD.rivers)assert.equal(Grid.river(b,a),name);
const reachable=new Set([0]);
for(const i of reachable)for(const j of Grid.neighbors[i])
  if(j>=0&&'cos'.includes(BOARD.terrain[j]))reachable.add(j);
for(const port of ['Gibraltar','Dover','Calais','Ostend','Dunkirk','Brest','Cherbourg','Le Havre','Portsmouth',
  'Southampton','Plymouth','Bristol','Liverpool','Casablanca','Oran','Algiers','Tunis','Tripoli']){
  const i=War.site(port);
  assert.ok(Grid.neighbors[i].some(j=>reachable.has(j)),port);
}

function valid(s){
  const live=s.units.filter(u=>u.hp>0);
  assert.equal(new Set(live.map(u=>u.pos)).size,live.length);
  for(const u of live){
    assert.ok(!Grid.water(u.pos));
    assert.ok(u.hp<=u.max);
    assert.ok([War.scenarios[s.id].home,War.scenarios[s.id].enemy].includes(Grid.country(u.pos)));
  }
  for(const g of s.goals){
    const u=War.at(s,g.pos);
    if(u)assert.equal(g.lost,u.enemy);
  }
}
// A simple player strategy must be able to win the defensive scenario.
function defend(s){
  for(const u of s.units.filter(a=>!a.enemy&&a.hp)){
    const {attacks,costs}=War.moves(s,u);
    const enemies=[...attacks].map(i=>War.at(s,i)).sort((a,b)=>a.hp-b.hp);
    if(enemies.length){
      const d=enemies[0];
      if(u.hp>1 || d.hp<=War.damage(s,u,d))assert.ok(War.order(s,u.id,d.pos));
    }else{
      const goals=s.goals.map(g=>g.pos).filter(i=>!War.at(s,i)||i===u.pos);
      const near=i=>Math.min(...goals.map(j=>Math.hypot(Grid.x(j)-Grid.x(i),Grid.y(j)-Grid.y(i))));
      const moves=[...costs.keys()].filter(i=>costs.get(i)<=u.mp || u.trail[0]!==i ||
        s.goals.some(g=>g.pos===i));
      const target=[u.pos,...moves].sort((a,b)=>near(a)-near(b))[0];
      if(near(target)<near(u.pos))assert.ok(War.order(s,u.id,target));
    }
    if(u.spent)assert.equal(War.moves(s,u).costs.size,0);
  }
}

{
  const id='saar',sc=War.scenarios[id];
  for(const active of [true,false]){
    const s=War.create(id);
    for(const u of s.units)assert.equal(Grid.country(u.pos),u.enemy?sc.enemy:sc.home);
    assert.equal(War.order(s,0,0),false);
    for(let t=0;t<sc.turns&&!s.result;t++){
      valid(s);
      if(active)defend(s);
      valid(s);War.end(s);valid(s);
    }
    assert.equal(s.result,active?'Victory':'Defeat');
    const done=JSON.stringify(s);War.end(s);
    assert.equal(JSON.stringify(s),done);
    console.log(sc.title,s.result,'turn',s.turn);
  }
}
// Check the complete road and bridge topology, and a demolition from each side.
const bridgeKeys=new Set(Grid.bridges.map(([i,j])=>Grid.key(i,j)));
for(const [i,j] of BOARD.roads){
  assert.equal(bridgeKeys.has(Grid.key(i,j)),!!Grid.river(i,j));
}
for(const [i,j] of Grid.bridges)assert.equal(Grid.bridge(i,j),Grid.bridge(j,i));
{
  const s=War.create('saar'),p=s.units[0],a=p.pos;
  const b=War.crossings(s,p).find(q=>War.at(s,q));
  const other=War.at(s,b);
  assert.equal(War.engineer(s,p.id,a),false);
  assert.equal(War.engineer(s,p.id,b),true);
  assert.equal(War.destroyed(s,b,a),true);
  assert.equal(War.engineer(s,p.id,b),false);
  assert.equal(War.moves(s,p).costs.size,0);
  assert.equal(War.engineer(s,other.id,a),true);
  assert.equal(s.broken.length,0);
  const t=War.create('saar');
  const empty=War.crossings(t,t.units[0]).find(q=>!War.at(t,q));
  assert.equal(War.moves(t,t.units[0]).costs.get(empty),0.5);
  const u=t.units[0].id;
  assert.equal(War.engineer(t,u,empty),true);
  War.end(t);
  assert.ok((War.moves(t,t.units[0]).costs.get(empty)??Infinity)>1);
  assert.equal(War.destroyed(t,empty,a),true);
  assert.ok(War.restore({id:t.id,commands:t.commands,digest:t.digest}));
  assert.equal(War.restore({id:t.id,commands:[[1,-1,0]]}),null);
}
const sc=War.scenarios.convoy;
for(const name of sc.ports)for(const target of sc.goals){
  const from=War.site(name),to=War.site(target),path=War.voyage(from,to);
  let last=from;
  for(const i of path){
    assert.ok(Grid.neighbors[last].includes(i));
    assert.ok(i===to||reachable.has(i));
    last=i;
  }
  assert.equal(last,to);
  const rock=War.site('Gibraltar');
  assert.ok(path.some(i=>Math.hypot(Grid.x(i)-Grid.x(rock),Grid.y(i)-Grid.y(rock))<7));
}
for(const active of [false,true]){
  const s=War.create('convoy');
  for(let t=0;t<sc.turns&&!s.result;t++){
    if(active&&t<3){
      if(t)assert.equal(War.dispatch(s,2-t,s.goals[0].pos),false);
      assert.ok(War.dispatch(s,2-t,s.goals[t].pos));
      assert.equal(War.dispatch(s,0,s.goals[2].pos),false);
    }
    War.end(s);
    assert.equal(new Set(s.units.map(u=>u.pos)).size,3);
  }
  assert.equal(s.result,active?'Victory':'Defeat');
  console.log(sc.title,s.result,'turn',s.turn);
}
console.log(Grid.count,'hexes,',seen.size,'sites,',BOARD.roads.length,'road links,',
  BOARD.rivers.length,'river edges and',Grid.bridges.length,'bridges verified.');

// Independently price each candidate from the printed map. The C value is
// half-points, while the web API exposes whole or fractional movement points.
{
  const state=War.create('west');
  let checked=0,mixed=0;
  for(const u of state.units.filter(u=>u.ready)){
    const opts=War.moves(state,u);
    for(const [to,path] of opts.routes){
      assert.equal(path.at(-1),to);
      assert.equal(path[0],u.pos);
      assert.equal(new Set(path).size,path.length);
      let spent=0,roads=0;
      for(let i=1;i<path.length;i++){
        const a=path[i-1],b=path[i],t=BOARD.terrain[b];
        assert.ok(Grid.neighbors[a].includes(b));
        assert.ok(!War.at(state,b));
        if(Grid.road(a,b)){roads++;spent+=.5;}
        else{
          const cost=Grid.city.has(b)?1:'fh'.includes(t)?2:'mw'.includes(t)?3:1;
          spent+=cost+(Grid.river(a,b)?3:0);
        }
      }
      assert.equal(opts.roadSteps.get(to),roads);
      assert.equal(opts.costs.get(to),spent);
      if(spent>u.mp){
        assert.equal(path.length,2);
        assert.ok(Grid.river(u.pos,to)&&!Grid.road(u.pos,to));
      }
      if(roads && roads<path.length-1)mixed++;
      checked++;
    }
  }
  assert.ok(mixed>0);
  for(const id of [0,1]){
    const u=state.units[id],opts=War.moves(state,u);
    const [to,path]=[...opts.routes].find(([p,r])=>r.length===u.mp*2+1);
    assert.equal(opts.costs.get(to),u.mp);
    assert.ok(War.order(state,id,to));
    assert.deepEqual(state.units[id].trail,path);
    assert.ok(War.undo(state));
  }
  console.log(checked,'routes priced independently including',mixed,'mixed road and terrain moves.');
}

// Marne (field) and Doubs (forest). The inactive side pays nothing.
for(const [id,to,cost] of [[5,41390,4],[6,45585,5]]){
  const s=War.create('west'),start=s.units[id].pos,original=s.digest;
  assert.equal(War.moves(s,s.units[id]).costs.get(to),cost);
  assert.ok(War.order(s,id,to));
  assert.equal(s.units[id].pos,start);
  assert.equal(s.units[id].fordLeft,cost-2);
  assert.equal(s.units[id].ready,false);
  assert.ok(War.undo(s));
  assert.equal(s.digest,original);
  assert.ok(War.order(s,id,to));
  const replay=War.restore(JSON.parse(JSON.stringify(s)));
  assert.equal(replay.units[id].fordLeft,cost-2);
  for(let left=cost-2;left>0;left-=2){
    assert.ok(War.end(replay));
    assert.equal(replay.units[id].fordLeft,left);
    assert.equal(replay.units[id].pos,start);
    assert.ok(War.end(replay));
    assert.equal(replay.units[id].fordLeft,Math.max(0,left-2));
    assert.equal(replay.units[id].pos,left<=2?to:start);
    assert.equal(replay.units[id].ready,false);
  }
  assert.equal(replay.units[id].ford,-1);
  assert.ok(War.end(replay)&&War.end(replay));
  assert.equal(replay.units[id].ready,true);
}
