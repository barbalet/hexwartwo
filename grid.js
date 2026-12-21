// Both web views read the same compiled map and artwork from WebAssembly.
const HexAPI = new WebAssembly.Instance(HexModule).exports;
const BOARD = (() => {
  const c=HexAPI, bytes=new Uint8Array(c.memory.buffer), decode=new TextDecoder();
  const string=p=>decode.decode(bytes.subarray(p,bytes.indexOf(0,p)));
  const cities=Array.from({length:c.hw_sites()},(_,i)=>
    [c.hw_site_hex(i),string(c.hw_site_name(i)),c.hw_site_rank(i),...Art.offsets[i]]);
  return {...Art,cols:c.hw_columns(),rows:c.hw_rows(),radiusMiles:2.5,
    terrain:string(c.hw_map_terrain()),owners:string(c.hw_map_owners()),cities};
})();
// Map coordinates are in hex radii (2.5 statute miles). Side 0 faces NE.
const Grid = (() => {
  const {cols, rows, terrain, owners, countries, cities, rivers} = BOARD;
  const S = Math.sqrt(3), count = cols*rows;
  const x = i => S*(i%cols + (Math.floor(i/cols)%2)/2);
  const y = i => 1.5*Math.floor(i/cols);
  const vx = [0,S/2,S/2,0,-S/2,-S/2], vy = [-1,-.5,.5,1,.5,-.5];
  const neighbors = Array.from({length:count}, (_,i)=>
    Array.from({length:6},(_,k)=>HexAPI.hw_neighbor(i,k)));
  const country = i => countries[owners.charCodeAt(i)-65];
  const water = i => 'csol'.includes(terrain[i]);
  const city = new Map();
  for(const [i,name] of cities)city.set(i,city.has(i)?city.get(i)+' / '+name:name);
  const key = (a,b) => Math.min(a,b)*count+Math.max(a,b);
  const waterways = new Map(rivers.map(([a,b,name])=>[key(a,b),name]));
  const roads = new Map(BOARD.roads.map(([a,b,name])=>[key(a,b),name]));
  const road = (a,b)=>roads.get(key(a,b));
  const river = (a,b)=> waterways.get(key(a,b));
  const bridge = (a,b)=>road(a,b)&&river(a,b);
  const bridges = BOARD.roads.filter(([a,b])=>bridge(a,b));
  const ref = i => [i%cols+1,Math.floor(i/cols)+1].map(v=>String(v).padStart(3,'0')).join('·');
  function pick(u,v) {
    let close = -1, dist = Infinity;
    const r = Math.round(v/1.5);
    for(let j=Math.max(0,r-1);j<=Math.min(rows-1,r+1);j++){
      const c = Math.round(u/S-(j%2)/2);
      if(c<0 || c>=cols) continue;
      const i = j*cols+c, dx=Math.abs(u-x(i)), dy=Math.abs(v-y(i));
      const d = dx*dx+dy*dy;
      if(d<dist && dx<=S/2 && dy+dx/S<=1){ close=i; dist=d; }
    }
    return close;
  }
  const type = {
    p:'Open ground', f:'Forest', h:'Hills', m:'Mountains', a:'High peaks',
    w:'Marsh', d:'Desert', c:'Coastal water', s:'Sea', o:'Deep water', l:'Lake'
  };
  return {x,y,vx,vy,cols,rows,S,count,neighbors,country,city,ref,water,river,road,bridge,bridges,key,pick,type,
    width:S*(cols-.5),height:y(count-1)};
})();
