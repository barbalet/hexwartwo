// Compare every committed turn from the native executable to the actual
// embedded wasm module used by the offline page, including command replay.
const vm=require('node:vm'),fs=require('node:fs'),assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const {War,Grid,BOARD,core}=vm.runInNewContext(['core-wasm.js','board.js','grid.js','campaign.js']
  .map(p=>fs.readFileSync(p,'utf8')).join('\n')+
  '\n;({War,Grid,BOARD,core:new WebAssembly.Instance(HexModule).exports})',{atob,TextDecoder});
const output=execFileSync(process.argv[2]||'dist/hexsim',['all','all','1'],{encoding:'utf8'});
const expected=['scenario,policy,run,turn,held,friendly_strength,opposing_strength,result,digest'];
for(const id of Object.keys(War.scenarios)){
  for(const [policy,name] of ['balanced','hold','passive'].entries()){
    const s=War.create(id),sc=War.scenarios[id];
    for(let t=1;t<=sc.turns&&!s.result;t++){
      assert.ok(War.auto(s,policy));
      const sum=enemy=>s.units.filter(u=>u.enemy===enemy).reduce((a,u)=>a+u.hp,0);
      const result=s.result==='Victory'?1:s.result==='Defeat'?-1:0;
      expected.push([id,name,1,t,War.held(s),sum(false),sum(true),result,s.digest].join(','));
      assert.equal(new Set(s.units.filter(u=>u.hp).map(u=>u.pos)).size,s.units.filter(u=>u.hp).length);
    }
    assert.ok(s.result);
    if(policy===0)assert.equal(s.result,'Victory');
    if(policy===2)assert.equal(s.result,'Defeat');
    const replay=War.restore({id,commands:s.commands});
    assert.equal(replay.digest,s.digest);
    assert.deepEqual(replay.units,s.units);
  }
}
assert.equal(output.trim(),expected.join('\n'));
for(let i=0;i<Grid.count;i++){
  assert.equal(String.fromCharCode(core.hw_terrain(i)),BOARD.terrain[i]);
  for(let k=0;k<6;k++){
    const j=Grid.neighbors[i][k];
    assert.equal(j,core.hw_neighbor(i,k));
    assert.equal(Boolean(core.hw_roads(i)&(1<<k)),!!Grid.road(i,j));
    assert.equal(Boolean(core.hw_rivers(i)&(1<<k)),!!Grid.river(i,j));
  }
}
console.log(expected.length-1,'turns match across C and WebAssembly. All hex edges and policies verified.');

// Compare the complete Allied × Axis strategy matrix at every handoff.
// The date and acting side describe the order. Metrics describe the next
// playable state, including any events triggered when that date ended.
const detailed=execFileSync(process.argv[2]||'dist/hexsim',['west','all','1','all'],{encoding:'utf8'});
const rows=detailed.trim().split('\n').slice(1);
const policies=['balanced','hold','passive'];
let row=0,armistices=0,continued=0;
for(const allied of policies)for(const axis of policies){
  const s=War.create('west'), dates=new Set();
  assert.equal(s.units.filter(u=>u.hp).length,67);
  assert.equal(s.units.filter(u=>u.neutral).length,9);
  assert.equal(s.goals.filter(g=>g.control<0).length,4);
  assert.equal(s.calendar,19390903);
  assert.equal(s.active,0);
  assert.equal(War.held(s),10);
  const group=(cmd)=>s.units.filter(u=>u.hp&&u.badge===cmd);
  assert.equal(group('BEF').length,4);
  assert.ok(group('BEF').every(u=>Grid.country(u.pos)==='United Kingdom'));
  assert.equal(War.moves(s,group('G1')[0]).costs.size,0);
  assert.equal(War.moves(s,group('BE')[0]).costs.size,0);
  assert.equal(War.groupOrder(s,group('G1')[0].group),false);
  for(let t=1;t<=War.scenarios.west.turns;t++){
    assert.equal(s.active,(t-1)%2);
    assert.equal(s.turn,t);
    dates.add(s.calendar);
    if(s.calendar===19391003)assert.ok(group('BEF').every(u=>Grid.country(u.pos)==='France'));
    if(s.calendar===19400510)assert.equal(s.units.filter(u=>u.neutral).length,0);
    if(s.calendar===19440606&&s.active===0)assert.equal(group('U1').length,8);
    if(s.calendar===19440815&&s.active===0)assert.equal(group('U7').length,5);
    const date=String(s.calendar).replace(/^(....)(..)(..)$/, '$1-$2-$3');
    const values=[date,s.phase,t,s.active?'Axis':'Allies',allied,axis,1];
    assert.ok(War.auto(s,policies.indexOf(s.active?axis:allied)));
    const result=s.result==='Victory'?1:s.result==='Defeat'?-1:0;
    values.push(War.held(s),s.rhine,s.goals[0].lost?'Axis':'Allies',s.sides[0].strength,s.sides[1].strength,
      s.sides[0].reserve,s.sides[1].reserve,s.air,Number(s.fallen),result,s.digest);
    assert.equal(values.join(','),rows[row++]);
    if(s.result)assert.equal(s.result==='Victory',!s.goals[0].lost&&War.held(s)>=14&&s.rhine>=3);
  }
  if(s.fallen)armistices++;else continued++;
  assert.equal(dates.size,227);
  assert.equal(s.calendar,19450508);
  assert.ok(s.result);
  assert.equal(War.auto(s,0),false);
  assert.equal(War.restore({id:'west',commands:s.commands,digest:s.digest}).digest,s.digest);
}
assert.equal(row,rows.length);
assert.ok(armistices&&continued);
console.log(row,'campaign turns match across all nine pairings.',armistices,'armistices and',continued,'continued defenses.');

// The viewer must reproduce every linked C result including the survivor
// identities and the last result of each operation.
const battles=execFileSync(process.argv[2]||'dist/hexsim',['battles'],{encoding:'utf8'})
    .trim().split('\n').slice(1).map(line=>line.split(','));
assert.equal(battles.length,400);
assert.equal(battles.length,War.battles.length);
const run=War.battle(0);
for(const [i,row] of battles.entries()){
  if(i)assert(War.nextBattle(run));
  assert.equal(run.battle,i);
  const before=run.digest;
  while(!run.result)assert(War.auto(run));
  assert.equal(run.digest,Number(row.at(-1)));
  if(i%War.operationSize===War.operationSize-1){
    const replay=War.replayBattle(run);
    assert.equal(replay.digest,before);
    assert.equal(War.restore({id:run.id,origin:run.origin,commands:run.commands}).digest,run.digest);
    assert.equal(War.battle(i).digest,before);
  }
}
assert(!War.nextBattle(run));
console.log(battles.length+' linked battle outcomes match C, including seek and replay.');
