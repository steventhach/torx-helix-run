from bake import *
from PIL import Image
from io import BytesIO
from os import environ
art=Path(environ.get("TORX_ART","../../art"))

def sample(name,num,start,end):
    id=next(i for i in range(5) if (name,num,start,end) in tracks(i))
    raw=Path('HelixCapture.h').read_text().split('capture'+name+str(id)+'[][9]={')[1].split('};')[0]
    return np.array([float(x) for x in re.findall(r'(-?\d+\.\d+)f',raw)]).reshape(-1,9,3)
import json,struct,subprocess
work=Path('BuildWork'); work.mkdir(exist_ok=True)
source=Path('HelixPose.h').read_text()
def insert(key,value):
 global source
 assert source.count(key)==1,key
 source=source.replace(key,value+'\n'+key)
insert('    auto& drape=m.drape[i];',"""    hip={0,0,.96f}; up=Z;right=X;front=Y;neck=hip+up*(.535f*stature);
    auto boneAt=[&](int n,V p){if(!m.manual)printf("%d %u %f %f %f\\n",n,m.size(),p.x,p.y,p.z);};
    boneAt(0,hip);""")
insert('        V headUp=', '        boneAt(1,neck);')
source=source.replace('auto pose=m.manual?m.control:expression(g.now,id,effort,hurt,fold,air);','auto pose=m.control;')
insert('            drawCape','            boneAt(15,drape.panel[0][5].p);')
insert('            suit.wrap(neck-up*.143f','            boneAt(0,hip);')
insert('            float thigh=',"""            int offset=s<0?2:8;
            socket=hip+X*(s*.096f);
            joint=socket-Z*.429f+Y*.018f;
            ankle=socket-Z*.856f;
            pitch=0;
            boneAt(offset,socket);""")
insert('            suit.wrap(ankle,joint','            boneAt(offset+1,joint);')
insert('            V toe=', '            boneAt(offset+2,ankle);')
insert('            float arm=gv?',"""            shoulder=hip+Z*(.437f*stature)+X*(s*.195f*build);
            elbow=shoulder+V{s*.231f,0,-.222f};
            wrist=elbow+V{s*.182f,.044f,-.207f};
            boneAt(s<0?5:11,shoulder);""")
insert('        suit.wrap(wrist,elbow','        boneAt(s<0?6:12,elbow);')
insert('        V along=(wrist','        boneAt(s<0?7:13,wrist);')
(work/'Bind.cpp').write_text('#include <cstdio>\n'+source.replace('#pragma once','')+"""
int main(){
 using namespace helix;
 for(int n=0;n<5;++n){
   Game g;g.select(n);Geo m;m.portrait=true;
   printf("model %d\\n",n);runner(m,g,0);
   char file[60];sprintf(file,"BuildWork/rig%d.bin",n);
   FILE* f=fopen(file,"wb");fwrite(m.vertices.data(),sizeof(Vert),m.size(),f);fwrite(m.indices.data(),4,m.indices.size(),f);fclose(f);
   Expression targets[]={{1},{0,1},{0,0,1},{0,0,0,1},{0,0,0,0,1},{0,0,0,0,0,1}};
   sprintf(file,"BuildWork/face%d.bin",n);
   f=fopen(file,"wb");
   for(Expression target:targets){
       Geo shape;shape.manual=true;shape.portrait=true;shape.control=target;runner(shape,g,0);
       if(shape.size()!=m.size())return 2;
       for(unsigned int j=0;j<m.size();j++){
           V delta=shape.vertices[j].pos-m.vertices[j].pos;
           fwrite(&delta,sizeof(V),1,f);
       }
   }
   fclose(f);
   printf("end %u\\n",m.size());
 }
}""")
subprocess.run(['g++','-O2','-std=c++17','-I.','-o','BuildWork/Bind.exe','BuildWork/Bind.cpp'],check=True)
data=subprocess.check_output(['BuildWork/Bind.exe']).decode().split('model ')[1:]
out=Path('../public/rigs');out.mkdir(exist_ok=True)
def xyz(v):return np.asarray(v)[...,[0,2,1]]*[1,1,-1]
def unit(v):return v/np.maximum(1.e-8,np.linalg.norm(v,axis=-1,keepdims=True))
def quat(a,b):
 a=unit(a);b=unit(b)
 return unit(np.r_[np.cross(a,b),1+np.dot(a,b)])
def local(a,b):
 v,w=-a[:3],a[3]; x,y=b[:3],b[3]
 return unit(np.r_[v*y+w*x+np.cross(v,x),w*y-v@x])
for id,raw in enumerate(data):
 lines=raw.splitlines(); count=int(lines[-1].split()[1])
 blob=(work/f'rig{id}.bin').read_bytes()
 vals=np.frombuffer(blob,'<f4',count*9).reshape(-1,9)
 faces=np.frombuffer(blob,'<u4',offset=count*36).reshape(-1,3)
 points=xyz(vals[:,:3]);normals=unit(xyz(vals[:,3:6]))
 normals[np.linalg.norm(normals,axis=1)<.5]=[0,1,0]
 joints=np.zeros((count,4),'<u2');weights=np.zeros((count,4));weights[:,0]=1
 extras=id in (2,3)
 total=19 if extras else 15
 piv=np.zeros((total,3))
 for line in lines[1:-1]:
  i,start,*pos=line.split();i=int(i);piv[i]=xyz(np.array(pos,float));joints[int(start):,0]=i
 piv[14]=piv[0]+[0,.162,0]
 parent=[-1,14,0,2,3,14,5,6,0,8,9,14,11,12,0]
 titles=['Hips','Head']+[s+n for s in ('Left','Right') for n in ('UpLeg','Leg','Foot','Arm','ForeArm','Hand')]+['Spine']
 body=joints[:,0]==0
 amount=np.clip((points[:,1]-1)/.24,0,1)
 joints[body,1]=14;weights[body,1]=amount[body];weights[body,0]=1-amount[body]
 for i in [3,4,6,7,9,10,12,13]:
  mask=joints[:,0]==i;v=points[mask]-piv[i]
  w=.32*np.clip(1-np.linalg.norm(v,axis=1)/.106,0,1)
  weights[mask,1]=w;weights[mask,0]=1-w;joints[mask,1]=parent[i]
 if extras:
  # Distribute the cape and ponytail along controls that can also be keyed by hand.
  cape=id==2
  mask=(joints[:,0]==15) if cape else ((joints[:,0]==1)&(points[:,2]>.120)&(points[:,1]>1.30))
  begin=piv[15,2] if cape else .119
  extent=.925 if cape else .475
  assert mask.sum()>100
  for j in range(4):
   s=j/4
   piv[15+j]=[0,(1.36-.72*s) if cape else (1.72-.21*s),begin+s*extent]
   titles.append(('Cape' if cape else 'Ponytail')+str(j+1))
   parent.append((14 if cape else 1) if j==0 else 14+j)
  u=np.clip(4*(points[mask,2]-begin)/extent,0,2.99999)
  first=np.floor(u).astype(int)
  joints[mask,:2]=np.stack([15+first,16+first],axis=1)
  weights[mask,:2]=np.stack([1-u+first,u-first],axis=1)
 joints[weights==0]=0
 assert np.allclose(weights.sum(1),1) and faces.max()<count
 buf=bytearray();views=[];acc=[]
 def view(b):
  views.append(dict(buffer=0,byteOffset=len(buf),byteLength=len(b)));buf.extend(b);buf.extend(bytes(-len(buf)%4));return len(views)-1
 def add(arr,kind,typ=5126,bounds=False):
  arr=np.array(arr,{5126:'<f4',5121:'u1',5123:'<u2',5125:'<u4'}[typ])
  assert np.isfinite(arr).all()
  a=dict(bufferView=view(arr.tobytes()),count=len(arr),componentType=typ,type=kind)
  if bounds:a.update(min=arr.min(axis=0).reshape(-1).tolist(),max=arr.max(axis=0).reshape(-1).tolist())
  acc.append(a);return len(acc)-1
 skin=vals[:,8]<-5
 face=vals[:,8]<-10.5
 # Compact the three material groups independently. Only the face has morph data.
 prim=[];images=[]
 morphNames=['eyeBlinkLeft','eyeBlinkRight','jawOpen','browDown','mouthSmile','eyeSquint']
 moves=xyz(np.fromfile(work/f'face{id}.bin','<f4').reshape(6,count,3))
 assert np.max(np.abs(moves[:,~face,:]))<1.e-7
 for mat,sel in enumerate([(skin&~face)[faces[:,0]],~skin[faces[:,0]],face[faces[:,0]]]):
  used,idx=np.unique(faces[sel].flatten(),return_inverse=True)
  assert len(used)<65536
  start=len(views)
  at=dict(POSITION=add(points[used],'VEC3',bounds=True),NORMAL=add(normals[used],'VEC3'),
          JOINTS_0=add(joints[used],'VEC4',5121),WEIGHTS_0=add(weights[used],'VEC4'))
  if mat==1:
   at['COLOR_0']=add(np.clip(vals[used,6:9],0,1),'VEC3')
  else:
   uv=vals[used,6:8].copy().astype(float)
   im=Image.open(art/(('Suit' if mat==0 else 'Face')+str(id)+'.png')).convert('RGB')
   size=np.array(im.size)
   assert min(size)>0  # Original UVs are normalized across source sheet sizes.
   px=uv*size
   lo=np.maximum(0,np.floor(px.min(0)-16)).astype(int)
   hi=np.minimum(size,np.ceil(px.max(0)+16)).astype(int)
   im=im.crop((*lo,*hi))
   at['TEXCOORD_0']=add((px-lo)/(hi-lo),'VEC2')
   raw=BytesIO();im.save(raw,format='JPEG',quality=94,subsampling=0,optimize=True)
  for v in views[start:]:v['target']=34962
  item=dict(attributes=at,indices=add(idx.flatten(),'SCALAR',5123),material=mat)
  views[-1]['target']=34963
  if mat!=1:images.append(dict(bufferView=view(raw.getvalue()),mimeType='image/jpeg'))
  if mat==2:
   item['targets']=[dict(POSITION=add(m[used],'VEC3',bounds=True)) for m in moves]
  prim.append(item)
 nodes=[]
 for i,p in enumerate(parent):
  node=dict(name=titles[i],translation=(piv[i] if p<0 else piv[i]-piv[p]).tolist())
  kids=[k for k,j in enumerate(parent) if j==i]
  if kids:node['children']=kids
  nodes.append(node)
 nodes.append(dict(name=names[id],mesh=0,skin=0))
 nodes.append(dict(name=names[id]+'Face',mesh=1,skin=0))
 inverse=np.tile(np.eye(4),(total,1,1));inverse[:,3,:3]=-piv
 ibm=add(inverse.reshape(total,16),'MAT4')
 animations=[]
 for clip in tracks(id):
  d=xyz(sample(*clip));anim=dict(name=clip[0],samplers=[],channels=[])
  times=add(np.arange(len(d))/60,'SCALAR',bounds=True)
  def track(j,values,path='rotation'):
   index=len(anim['samplers'])
   anim['channels'].append(dict(sampler=index,target=dict(node=j,path=path)))
   anim['samplers'].append(dict(input=times,output=add(values,'SCALAR' if path=='weights' else 'VEC4' if path=='rotation' else 'VEC3'),interpolation='LINEAR'))
  q=np.zeros((len(d),15,4));q[:,:,3]=1
  for k,row in enumerate(d):
   q[k,14]=quat([0,1,0],row[0])
   for ix,j in enumerate([2,3,5,6,8,9,11,12]):
    q[k,j]=quat(piv[j+1]-piv[j],row[ix+1])
   for j in (7,13):q[k,j]=q[k,j-1]
  for j in [14,1,2,3,4,5,6,8,9,10,11,12]:
   rot=np.array([local(frame[parent[j]],frame[j]) for frame in q])
   for k in range(1,len(rot)):
    if rot[k-1]@rot[k]<0:rot[k]*=-1
   assert np.allclose(np.linalg.norm(rot,axis=1),1)
   track(j,rot)
  pos=np.tile(piv[0],(len(d),1))
  pos[:,1]=.11-.429*np.minimum(d[:,1,1]+d[:,2,1],d[:,5,1]+d[:,6,1])
  if clip[0]=='Jump':
   pos[:,1]=.91  # native air envelope is applied once by the game clock
  track(0,pos,'translation')
  phase=np.linspace(0,1,len(d)); intensity=np.sin(np.pi*phase)**2
  blink=np.exp(-((phase-.60)/.053)**2) if clip[0]=='Duck' else np.zeros_like(phase)
  facial=np.stack([blink,blink,.15+.4*intensity,.21+.39*intensity,.03*intensity,.12+.26*intensity],axis=1)
  track(total+1,facial.flatten(),'weights')
  if extras:
   for j in range(4):
    pitch=.09*np.sin(phase*4*np.pi-j*.78)
    if clip[0]=='Jump':pitch+=intensity*(.21 if id==2 else .12)
    if clip[0]=='Duck':pitch-=intensity*.11
    roll=.053*np.cos(phase*2*np.pi-j*.58)
    track(15+j,unit(np.stack([pitch*.5,roll*.5,roll*0,np.ones_like(phase)],axis=1)))
  animations.append(anim)
 assert len(animations)==3
 doc=dict(asset=dict(version='2.0',generator='TorX rig export'),scene=0,scenes=[dict(nodes=[0,total,total+1])],nodes=nodes,
  skins=[dict(joints=list(range(total)),skeleton=0,inverseBindMatrices=ibm)],animations=animations,
  images=images,textures=[dict(source=0),dict(source=1)],
  meshes=[dict(primitives=prim[:2]),dict(primitives=prim[2:],weights=[0]*6,extras=dict(targetNames=morphNames))],accessors=acc,bufferViews=views,buffers=[dict(byteLength=len(buf))],
  materials=[dict(doubleSided=True,pbrMetallicRoughness=dict(baseColorTexture=dict(index=0),roughnessFactor=.53,metallicFactor=.16)),dict(doubleSided=True,pbrMetallicRoughness=dict(metallicFactor=.32,roughnessFactor=.41)),dict(doubleSided=True,pbrMetallicRoughness=dict(baseColorTexture=dict(index=1),metallicFactor=0,roughnessFactor=.63))])
 js=json.dumps(doc,separators=(',',':')).encode();js+=b' '*(-len(js)%4)
 pack=struct.pack
 (out/(names[id]+'.glb')).write_bytes(pack('<4sIII4s',b'glTF',2,len(js)+len(buf)+28,len(js),b'JSON')+js+pack('<I4s',len(buf),b'BIN\0')+buf)
 print(names[id],count,len(faces),[c[1] for c in tracks(id)])
