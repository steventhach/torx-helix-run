import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';
const tau = Math.PI * 2, radius = 10.25;
export function buildArena(scene, anisotropy) {
const materials = {
  steel: new T.MeshStandardMaterial({color: 0x3c4a55, roughness: .49, metalness: .45, side: T.DoubleSide}),
  dark: new T.MeshStandardMaterial({color: 0x202b33, roughness: .57, metalness: .37, side: T.DoubleSide}),
  brass: new T.MeshStandardMaterial({color: 0x8d651f, roughness: .32, metalness: .32}),
  amber: new T.MeshBasicMaterial({color: 0xffb14d}),
  blue: new T.MeshBasicMaterial({color: 0x9ce9ff}),
  violet: new T.MeshBasicMaterial({color: 0xbc94ff}),
};

const boxGeometry = new T.BoxGeometry(1, 1, 1);
function box(parent, width, height, depth, material, x = 0, y = 0, z = 0) {
  const mesh = new T.Mesh(boxGeometry, material);
  mesh.scale.set(width, height, depth);
  mesh.position.set(x, y, z);
  parent.add(mesh);
  return mesh;
}

function location(theta, r = radius, y = 0, result = new T.Vector3()) {
  return result.set(Math.cos(theta) * r - radius, y, -Math.sin(theta) * r);
}
function deckAt(distance, lateral = 0, height = 0, result) {
  return location(distance / radius, radius + lateral, distance * .12 + height, result);
}
// The same four course intervals cut every deck surface, edge and divider.
// UV.y is the unwrapped distance along the helix, even at the seam.
const holes = Array.from({length:4},()=>new T.Vector2(1000,1000));
function cuttable(source) {
  const material=source.clone();
  material.onBeforeCompile=shader=>{
    shader.uniforms.holes={value:holes};
    shader.vertexShader='varying float along;\n'+shader.vertexShader.replace('#include <begin_vertex>',
      '#include <begin_vertex>\n along=uv.y/.31;');
    shader.fragmentShader='uniform vec2 holes[4]; varying float along;\n'+shader.fragmentShader.replace(
      '#include <clipping_planes_fragment>',
      '#include <clipping_planes_fragment>\n for(int i=0;i<4;i++) if(along>holes[i].x && along<holes[i].y) discard;');
  };
  return material;
}
function deckStrip(low, high, height, material, from = -tau, to = tau, pieces = 176, heightAt = null) {
  const positions = [], indices = [], uv = [];
  for (let i = 0; i <= pieces; i++) {
    const theta = from + (to - from) * i / pieces;
    const y = heightAt ? heightAt(theta) : theta * radius * .12;
    for (const r of [low, high]) {
      positions.push(...location(theta, radius + r, y + height).toArray());
      uv.push((r - low) * .5, theta * radius * .31);
    }
    if (i) {
      const index = i * 2;
      indices.push(index - 2, index - 1, index, index - 1, index + 1, index);
    }
  }
  const geometry = new T.BufferGeometry();
  geometry.setAttribute('position', new T.Float32BufferAttribute(positions, 3));
  geometry.setAttribute('uv', new T.Float32BufferAttribute(uv, 2));
  geometry.setIndex(indices);
  geometry.computeVertexNormals();
  scene.add(new T.Mesh(geometry, heightAt ? material : cuttable(material)));
}

const textures = new T.TextureLoader();
function texture(file) {
  const map = textures.load('./arena/' + file + '.jpg');
  map.colorSpace = T.SRGBColorSpace; map.anisotropy = Math.min(4,anisotropy);
  map.wrapS = map.wrapT = T.RepeatWrapping;
  return map;
}

const floor = new T.MeshStandardMaterial({
  color: 0x829db8, map: texture('Deck'), metalness: .33, roughness: .63, side: T.DoubleSide
});
floor.bumpMap = floor.map;
floor.bumpScale = .035;
deckStrip(-3.15, 3.15, 0, floor);
deckStrip(-3.23, 3.23, -.18, materials.dark);
for (const side of [-1, 1]) {
  const edge = side * 3.13;
  deckStrip(edge - .064, edge + .064, .027, materials.steel);
  deckStrip(edge - .018, edge + .018, .035, materials.blue);
}
for (const laneDivider of [-1.42, 0, 1.42])
  deckStrip(laneDivider - .012, laneDivider + .012, .009, materials.steel);

const walls = [];
function cylinderWall(r, height, map, repeats, color) {
  map.repeat.set(repeats, 3);
  const wall = new T.Mesh(new T.CylinderGeometry(r, r, height, 48, 1, true),
    new T.MeshStandardMaterial({color, map, side: T.DoubleSide, roughness: .72}));
  wall.position.x = -radius;
  scene.add(wall); walls.push(wall);
}
cylinderWall(6.61, 42, texture('Rack'), 32, 0x8297ad);
cylinderWall(29, 56, texture('Vault'), 3, 0x8aa3bb);

const temp = new T.Object3D();
function place(instances, index, theta, r, y, width, height, depth) {
  location(theta, r, y, temp.position);
  temp.rotation.set(0, theta, 0);
  temp.scale.set(width, height, depth);
  temp.updateMatrix();
  instances.setMatrixAt(index, temp.matrix);
}

const columns = 36, rows = 9;
const rackFrames = new T.InstancedMesh(boxGeometry, materials.dark, columns);
const lamps = new T.InstancedMesh(boxGeometry, new T.MeshBasicMaterial(), columns * rows * 2);
lamps.instanceColor = new T.InstancedBufferAttribute(new Float32Array(lamps.count * 3), 3);
lamps.instanceColor.setUsage(T.DynamicDrawUsage);
const lampPhase = [];
for (let rack = 0; rack < columns; rack++) {
  const theta = rack * tau / columns;
  place(rackFrames, rack, theta, 6.67, 0, .16, 42, .13);
  for (let row = 0; row < rows; row++) {
    for (let lamp = 0; lamp < 2; lamp++) {
      const id = (rack * rows + row) * 2 + lamp;
      place(lamps, id, theta + .044 + lamp * .042, 6.69, 2.53 * (row - 4) + .87, .021,
        lamp ? .044 : .39, lamp ? .20 : .072);
      lampPhase[id] = Math.sin(id * 1.37) * 2 + row * .28;
    }
  }
}
const racks = new T.Group();
racks.position.x = -radius;
rackFrames.position.x = lamps.position.x = radius;
racks.add(rackFrames, lamps);
scene.add(racks);

const walkwayRadius = 22.77;
const walkwayHeight = (theta, level) => level + Math.sin(theta) * 1.81;
const rovers = [];
for (const level of [-8.7, 1.65, 6.3]) {
  for (const [inner, outer, elevation] of [[22, 23.55, 0], [21.97, 22.05, .93]]) {
    deckStrip(inner - radius, outer - radius, elevation, materials.steel, 0, tau, 80,
      theta => walkwayHeight(theta, level));
  }
  const supports = new T.InstancedMesh(boxGeometry, materials.steel, 42);
  for (let index = 0; index < supports.count; index++) {
    const theta = index * tau / supports.count;
    place(supports, index, theta, 22, walkwayHeight(theta, level) + .47, .055, .94, .055);
  }
  scene.add(supports);
  const vehicle = new T.Group();
  box(vehicle, .9, .33, 1.2, materials.dark, 0, .23);
  box(vehicle, .7, .43, .67, materials.brass, 0, .52, .15);
  box(vehicle, .13, .11, .13, materials.amber, 0, .85, .19);
  for (const side of [-1, 1]) {
    box(vehicle, .16, .115, .025, materials.blue, side * .32, .28, -.606);
    for (const wheel of [-.37, .37]) box(vehicle, .13, .26, .24, materials.dark, side * .43, .13, wheel);
  }
  // Batch each vehicle into a single draw. The unit box is shared.
  const pieces = vehicle.children.map(mesh => {
    mesh.updateMatrix();
    const piece = boxGeometry.clone().applyMatrix4(mesh.matrix);
    const color = mesh.material.color.clone();
    if (mesh.material.isMeshBasicMaterial) color.multiplyScalar(3);
    const rgb = new Float32Array(piece.attributes.position.count * 3);
    for (let k = 0; k < rgb.length; k += 3) color.toArray(rgb,k);
    piece.setAttribute('color', new T.BufferAttribute(rgb,3));
    return piece;
  });
  vehicle.clear().add(new T.Mesh(mergeGeometries(pieces), new T.MeshStandardMaterial({vertexColors:true})));
  rovers.push({vehicle, level});
  scene.add(vehicle);
}

const laneMarks = new T.InstancedMesh(boxGeometry,
  new T.MeshBasicMaterial({color:0x71c8e2,transparent:true,opacity:.47}), 3*32);
laneMarks.instanceMatrix.setUsage(T.DynamicDrawUsage);
laneMarks.frustumCulled = false;
scene.add(laneMarks);
const rails = new T.InstancedMesh(boxGeometry, new T.MeshBasicMaterial({toneMapped:false}), 36);
rails.instanceMatrix.setUsage(T.DynamicDrawUsage);
rails.instanceColor = new T.InstancedBufferAttribute(new Float32Array(36*3),3).setUsage(T.DynamicDrawUsage);
rails.frustumCulled = false;
scene.add(rails);
const tint = new T.Color();
const railBlue=new T.Color(0x9ce9ff), railGold=new T.Color(0xffac4f);
let lastLampTick=-1;
// Keep the helical surface fixed in camera space. Scroll the UVs with the race
// so the deck never snaps at a full revolution.
function environment(time, distance, gates, intensity, motion) {
  let used=0;
  for(const r of gates) {
    const s=r.mark-distance;
    if(r.width && s+r.width>=-16 && s<=42 && used<holes.length)holes[used++].set(s,s+r.width);
  }
  while(used<holes.length)holes[used++].set(1000,1000);
  const missing=(s,pad)=>holes.some(h=>s+pad>h.x&&s-pad<h.y);
  racks.rotation.y = -distance / radius; floor.map.offset.y = (distance * .31) % 1;
  for (const wall of walls) wall.rotation.y = -distance / radius;
  const lampTick=Math.floor(time*12);
  if(lampTick!==lastLampTick){
    lastLampTick=lampTick;
    for (let id = 0; id < lamps.count; id++) {
      const phase = .5 + .5 * Math.sin(time * 3.1 + lampPhase[id]);
      const state = .24 + .9 * phase ** 4 + intensity*.55;
      tint.setHex(id % 11 === 0 ? 0xffaa3b : 0x6eeaff).multiplyScalar(state);
      lamps.setColorAt(id, tint);
    }
    lamps.instanceColor.needsUpdate = true;
  }
  rovers.forEach(({vehicle, level}, index) => {
    const direction = index === 1 ? -1 : 1;
    const theta = .67 + 1.37 * index + time * .085 * direction;
    location(theta, walkwayRadius, walkwayHeight(theta, level), vehicle.position);
    vehicle.rotation.y = theta + (direction < 0 ? Math.PI : 0);
  });
  for (let id = 0; id < laneMarks.count; id++) {
    const s = (id%32)*1.6-12-distance%1.6;
    const x = (Math.floor(id/32)-1)*1.42;
    location(s/radius,radius+x,s*.12+.017,temp.position);
    temp.rotation.set(Math.atan(.12*radius/(radius+x)),s/radius,0,'YXZ');
    temp.scale.set(.033,.008,missing(s,.24)?0:.48);
    temp.updateMatrix();
    laneMarks.setMatrixAt(id,temp.matrix);
  }
  laneMarks.instanceMatrix.needsUpdate=true;
  for (let id = 0; id < rails.count; id++) {
    const s = -11 + (id % 18) * 2 - distance % 2;
    const wave=motion ? (.5+.5*Math.cos(s*.4+time*(2+2*intensity)))**3 : .5;
    const length=.21+intensity*(.22+.71*wave);
    tint.copy(railBlue).lerp(railGold,intensity*wave).multiplyScalar(.78+.65*intensity*wave);
    rails.setColorAt(id,tint);
    place(rails,id,s/radius,radius+3.13*(id<18?-1:1),s*.12+.043,.053,.026,missing(s,length/2)?0:length);
  }
  rails.instanceMatrix.needsUpdate = true;
  rails.instanceColor.needsUpdate = true;
}

  return {environment, deckAt};
}
