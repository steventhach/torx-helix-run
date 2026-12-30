from pathlib import Path
import numpy as np,re
root=Path('TorxHelix/Motion')
def read(num):
 text=(root/f'{num}.bvh').read_text()
 lines=text.split('MOTION')[0].splitlines()
 names=[]; parents=[]; offsets=[]; stack=[]
 for l in lines:
  w=l.split()
  if not w:continue
  if w[0] in ('ROOT','JOINT'):
   names.append(w[1]); parents.append(stack[-1] if stack else -1); stack.append(len(names)-1)
  if w[0]=='End':stack.append(-1)
  if w[0]=='OFFSET' and stack[-1]>=0:offsets.append(list(map(float,w[1:])))
  if w[0]=='}':stack.pop()
 frames=np.loadtxt(text.split('Frame Time:')[1].splitlines()[1:])
 pos={};rots=[]
 for i,name in enumerate(names):
  z,y,x=np.deg2rad(frames[:,3+i*3:6+i*3].T)
  a,b,c=np.cos(x),np.cos(y),np.cos(z);d,e,f=np.sin(x),np.sin(y),np.sin(z)
  R=np.array([[b*c,d*e*c-a*f,a*e*c+d*f],[b*f,d*e*f+a*c,a*e*f-d*c],[-e,d*b,a*b]]).transpose(2,0,1)
  j=parents[i]
  rots.append(R if i==0 else rots[j]@R)
  pos[name]=frames[:,:3] if i==0 else pos[names[j]]+rots[j]@offsets[i]
 h=pos['Hips']
 forward=h[-10]-h[10];forward[1]=0;forward/=np.linalg.norm(forward)
 up=np.array([0,1,0])
 mat=np.array([np.cross(forward,up),forward,up]).T
 return {n:(p-h)@mat*.056 for n,p in pos.items()},h@mat*.056

names=['Seven','GV','Goose-Black','jICE','xtina']
sets=[('127_03',249,68,'25',96,'29',82),('127_06',4,80,'26',99,'30',75),('127_07',13,80,'27',95,'31',286),('127_08',21,76,'28',88,'32',180),('09_01',13,88,'21',100,'37',254)]
def tracks(i):
 run,start,length,jump,j,duck,d=sets[i]
 return [('Run',run,start,start+length),('Jump','127_'+jump,j-48,j+48),('Duck','127_'+duck,d-56,d+76)]
pairs=[('Hips','Neck')]+[(side+a,side+b) for side in ['Left','Right'] for a,b in [('UpLeg','Leg'),('Leg','Foot'),('Arm','ForeArm'),('ForeArm','Hand')]]
def sample(name,num,start,end):
 p,h=read(num)
 d=np.stack([p[b]-p[a] for a,b in pairs],axis=1)[start:end+1:2]
 assert len(d)==(end-start)//2+1 and np.isfinite(d).all()
 d/=np.linalg.norm(d,axis=-1,keepdims=True)
 if name=='Run':
  delta=d[0]-d[-1]
  for i in range(5):d[-1-i]+=delta*(1-i/5)
 return d
def bake():
 out=['#pragma once','#include "HelixMesh.h"','namespace helix {','// CMU 127 and 09, BVH joint directions at 60 Hz. See Motion/READMEFIRST.txt.']
 for i in range(5):
  for clip in tracks(i):
   d=sample(*clip)
   out.append('inline constexpr V capture'+clip[0]+str(i)+'[][9]={')
   for row in d:
    out.append('{'+','.join('{'+','.join('%.5ff'%x for x in v)+'}' for v in row)+'},')
   out.append('};')
 out+=['template<size_t N> inline V motion(const V (&clip)[N][9],int bone,float phase){',
       '    float at=sat(phase)*(N-1);int i=(std::min)(int(at),int(N)-2);return blend(clip[i][bone],clip[i+1][bone],at-i).unit();','}']
 for action in ['Run','Jump','Duck']:
  out.append('inline V take'+action+'(int id,int bone,float phase){switch(id){')
  for i in range(5):out.append(f'case {i}:return motion(capture{action}{i},bone,phase);')
  out.append('default:return {};}}')
 out.append('}')
 Path('TorxHelix/Source/TorxHelix/HelixCapture.h').write_text('\n'.join(out)+'\n')
if __name__=='__main__':bake()
