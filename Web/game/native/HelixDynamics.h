#pragma once
#include "HelixMesh.h"
namespace helix {
// Attached fabric. Simulate in the runner's frame to decouple it from camera motion.
inline void constrain(Drape::Particle& a,Drape::Particle& b,float rest,float stiffness,bool pinned){
    V delta=b.p-a.p;
    V correction=delta*(stiffness*(1-rest/(delta.length()+1.e-7f)));
    b.p=b.p-correction*(pinned?1.f:.5f);
    if(!pinned)a.p=a.p+correction*.5f;
}
inline void dynamics(Drape& sim,const Game& g,int id,V neck,V right,V tie,float fold,float tuck,float hurt,float cycle){
    int cols=Drape::columns,rows=Drape::rows;
    double dt=g.now-sim.last;
    bool reset=sim.suit!=id||sim.round!=g.serial||dt<0||dt>.17;
    if(!reset&&dt<.00001)return;
    if(reset){sim.suit=id;sim.round=g.serial;sim.velocity=sim.wrinkle=0;for(auto& row:sim.weave)for(auto& st:row)st={};dt=1./90;}
    sim.last=g.now;
    int steps=(std::max)(1,int(std::ceil(dt*100)));
    float h=float(dt/steps),wind=sat((g.speed()-5.f)*.09f);
    float damp=std::exp(-h*6.4f);
    V top=neck-V{0,.119f,.076f};
    auto capeTarget=[&](int i,int j){
        float u=2.f*i/(cols-1)-1,t=float(j)/(rows-1);
        float foldHeight=.034f*std::sin(10*u+2*t)+.012f*std::sin(19*u);
        return top+right*(u*(.225f+.16f*t))+V{0,foldHeight+.068f*u*u-t*(.95f+.22f*fold+.089f*tuck),
                 -.026f*u*u-t*(.72f-.59f*fold-.24f*tuck-.16f*wind)+t*t*(foldHeight+.122f*u*u)};
    };
    for(int sub=0;sub<steps;sub++){
        float t=float(g.now-dt+(sub+1)*h);
        float demand=.34f*std::sin(2*cycle)+.61f*fold-.73f*tuck+1.08f*hurt;
        sim.velocity+=h*(780*(demand-sim.wrinkle)-27*sim.velocity);
        sim.wrinkle+=sim.velocity*h;
        // A closed fabric lattice between the belt and ribs. End rows stay sewn to the armor.
        // Neighboring samples exchange tension, with stiffer panels on the two armored suits.
        float strength=id==1||id==2?.46f:id==3?1.16f:.79f;
        constexpr int count=Drape::around;
        for(int j=1;j<Drape::levels-1;j++)for(int k=0;k<count;k++){
            auto& mesh=sim.weave;auto& p=mesh[j][k];
            float laplacian=mesh[j-1][k].displacement+mesh[j+1][k].displacement+
                mesh[j][(k+count-1)%count].displacement+mesh[j][(k+1)%count].displacement-4*p.displacement;
            float side=std::sin(k*tau/count);
            float compression=.54f+.52f*fold+.21f*side*std::sin(cycle);
            float pressure=strength*compression*std::sin(1.98f*j+side*2.6f+.88f*demand);
            p.speed+=h*(425*laplacian-1380*p.displacement+10*pressure-34*p.speed);
        }
        for(auto& row:sim.weave)for(auto& st:row)st.displacement+=h*st.speed;
        auto integrate=[&](Drape::Particle& part,V target,V acceleration,float resistance){
            if(reset)part.p=part.prev=target;
            V old=part.p;
            part.p=old+(old-part.prev)*damp+(acceleration+(target-old)*resistance)*(h*h);
            part.prev=old;
        };
        if(id==2){
            auto& grid=sim.panel;
            for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
                V target=capeTarget(i,j);
                auto& p=grid[j][i];
                if(!j){p.p=p.prev=target;continue;}
                float gust=std::sin(18*t-j*.68f+.53f*i);
                integrate(p,target,{2.9f*std::sin(12*t-.41f*j),-7.f-5*wind+13*hurt,-6.7f+6*wind+gust*6.8f},72+152.f/(1+j));
            }
            for(int pass=0;pass<5;pass++)for(int j=1;j<rows;j++)for(int i=0;i<cols;i++){
                auto& p=grid[j][i];
                float span=(.50f+.31f*j/(rows-1))/(cols-1);
                constrain(grid[j-1][i],p,.0875f,.86f,j==1);
                if(i)constrain(grid[j][i-1],p,span,.68f,false);
                if(j>=2)constrain(grid[j-2][i],p,.174f,.35f,j==2);
                if(i<cols-1)constrain(grid[j-1][i+1],p,std::sqrt(.00766f+span*span),.23f,j==1);
                p.p.z=(std::max)(p.p.z,.093f+.12f*p.p.y);
                p.p.y=(std::min)(p.p.y,top.y-.028f*j+.08f);
            }
        }
        if(id==3){
            auto& strand=sim.lock;
            strand[0].p=strand[0].prev=tie;
            for(int j=1;j<=10;j++){
                float f=j*.1f;
                V guide=tie+V{.05f*f*std::sin(t*11-4*f),-.48f*f,.079f*std::sin(f*5)-.138f*f};
                integrate(strand[j],guide,{2.6f*std::cos(14*t-3*f),-4.f-5*wind,-9.f+5.7f*std::cos(cycle*2-6*f)},118+180*(1-f));
            }
            for(int pass=0;pass<6;pass++)for(int j=1;j<=10;j++){
                constrain(strand[j-1],strand[j],.057f,.94f,j==1);
                if(j>=2)constrain(strand[j-2],strand[j],.111f,.38f,j==2);
                strand[j].p.y=(std::min)(strand[j].p.y,tie.y-.018f*j);
            }
        }
    }

}
inline void drawCape(Geo& m,Drape& sim){
    int cols=Drape::columns,rows=Drape::rows;
    for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
        auto& p=sim.panel;
        V tangent=p[j][(std::min)(i+1,cols-1)].p-p[j][(std::max)(0,i-1)].p;
        V flow=p[(std::min)(j+1,rows-1)][i].p-p[(std::max)(0,j-1)][i].p;
        float x=2.f*i/(cols-1)-1,t=float(j)/(rows-1);
        auto q=m.size();
        m.add(p[j][i].p,flow.cross(tangent).unit(),{(508+x*(100-14*t))/1671.f,(158+410*t)/941.f,-8});
        if(i&&j)m.face(q-cols-1,q-cols,q,q-1);
    }
    for(int j=1;j<rows;j++)for(int i:{0,cols-1})
        m.tube(sim.panel[j-1][i].p,sim.panel[j][i].p,.004f,{.019f,.52f,.61f},5);
}
} // namespace helix
