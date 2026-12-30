// Run after rigs.py. Reuse the full rigs' vertices, skin, UVs and animation.
// Only the alternate triangle indices are shipped to touch devices.
import {readFileSync,writeFileSync} from 'node:fs';
import {MeshoptSimplifier as meshopt} from 'three/addons/libs/meshopt_simplifier.module.js';
import {names} from '../core.js';

await meshopt.ready;
const folder=new URL('../public/rigs/',import.meta.url);
for(const name of names){
  const glb=readFileSync(new URL(name+'.glb',folder));
  const end=20+glb.readUInt32LE(12);
  const {meshes,accessors,bufferViews}=JSON.parse(glb.toString('utf8',20,end));
  function data(id,Type=Float32Array){
    const a=accessors[id], v=bufferViews[a.bufferView];
    if(v.byteStride || a.byteOffset || a.componentType!==(Type===Float32Array?5126:5123))
      throw Error('Unexpected rig layout');
    return new Type(glb.buffer,glb.byteOffset+end+8+v.byteOffset,v.byteLength/Type.BYTES_PER_ELEMENT);
  }
  const chunks=[];
  let before=0, after=0;
  for(const mesh of meshes)for(const part of mesh.primitives){
    const indices=data(part.indices,Uint16Array);
    const {POSITION,NORMAL,TEXCOORD_0,COLOR_0}=part.attributes;
    const position=data(POSITION), normal=data(NORMAL), surface=data(TEXCOORD_0??COLOR_0);
    const n=TEXCOORD_0==null?3:2;
    const attrs=new Float32Array(position.length/3*(3+n));
    for(let i=0;i<position.length/3;i++){
      attrs.set(normal.subarray(i*3,i*3+3),i*(3+n));
      attrs.set(surface.subarray(i*n,i*n+n),i*(3+n)+3);
    }
    const weights=[.012,.012,.012,...(n===2?[.15,.15]:[.02,.02,.02])];
    const [lod]=meshopt.simplifyWithAttributes(indices,position,3,attrs,3+n,weights,null,
      3*Math.ceil(indices.length/15),.009,['RegularizeLight','ErrorAbsolute']);
    before+=indices.length/3;
    after+=lod.length/3;
    const header=Buffer.alloc(8);
    header.writeUInt32LE(indices.length,0);
    header.writeUInt32LE(lod.length,4);
    chunks.push(header,Buffer.from(lod.buffer,lod.byteOffset,lod.byteLength));
  }
  console.log(name,before,after);
  writeFileSync(new URL(name+'.lod',folder),Buffer.concat(chunks));
}
