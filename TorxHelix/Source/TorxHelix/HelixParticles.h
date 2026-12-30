#pragma once
#include "HelixMesh.h"
#include "HelixQuarks.inl"

namespace helix {
// Interpolate the three.quarks simulation by absolute time. Rendering a second
// eye, a reflection or a paused frame never advances the particle system.
template<size_t N>
inline V pathAt(const baked::Key (&path)[N],float time,float duration){
    float frame=sat(time/duration)*float(N-1);
    int i=(std::min)(int(frame),int(N)-2);
    auto unpack=[](baked::Key k){return V{float(k.x),float(k.y),float(k.z)}*.001f;};
    return blend(unpack(path[i]),unpack(path[i+1]),frame-i);
}
inline float loopTime(double time,float period){
    return float(time-std::floor(time/period)*period);
}
// A tapered, crossed pair of ribbons. Visible from both eyes and in the
// reflection pass, with no sorting or camera orientation dependency.
inline void filament(Geo& m,V tail,V head,float width,V color){
    V span=head-tail;
    if(width<.001f||span.dot(span)<.000001f)return;
    V axis=span.unit();
    V x=axis.cross(std::abs(axis.z)>.88f?Y:Z).unit(),y=axis.cross(x);
    auto strip=[&](V direction,V normal){
        auto index=m.size();
        V w=direction*width;
        m.add(tail-w*.16f,normal,color*.18f);
        m.add(tail+w*.16f,normal,color*.18f);
        m.add(head+w,normal,color);
        m.add(head-w,normal,color);
        m.face(index,index+1,index+2,index+3);
    };
    strip(x,y);strip(y,x);
}
inline void quarkBurst(Geo& m,V source,V across,V along,float age,unsigned seed,
                       float intensity,bool electric,bool falling,int count){
    if(intensity<=.015f||age<0||age>1.48f)return;
    int budget=m.lite?count/3:count;
    for(int j=0;j<budget;j++){
        unsigned key=seed+unsigned(j)*1031u;
        float time=age-(1+ionNoise(key))*(falling?.17f:.049f);
        int index=(seed+13u*j)%(falling?36u:48u);
        float duration=falling?baked::showerDuration:baked::sparkDuration;
        float life=duration*(.79f+ionNoise(key+1)*.19f);
        if(time<=0||time>=life)continue;
        float size=(falling?baked::showerSize[index]:baked::sparkSize[index])*.0001f;
        auto point=[&](float t){
            V p=falling?pathAt(baked::shower[index],t,duration):pathAt(baked::spark[index],t,duration);
            return source+across*p.x+along*p.y+Z*p.z;
        };
        V head=point(time),tail=point(time-(falling?.046f:.029f));
        float fade=intensity*ease(time/.023f)*(1-ease((time/life-.44f)/.56f));
        V start=electric?V{.88f,4.6f,9.2f}:V{7.8f,3.12f,.45f};
        V end=electric?V{.085f,.54f,1.8f}:V{2.37f,.27f,.026f};
        V hot=blend(start,end,sat(time/life));
        filament(m,tail,head,size*(.81f+.51f*fade),hot*fade);
    }
}
inline void mapParticles(Geo& m,const Game& g,bool vr){
    if(g.phase==Phase::Hangar||g.phase==Phase::Finish)return;
    double travelled=g.viewDistance(vr);
    constexpr double interval=5.6;
    int sector=int(std::floor(travelled/interval));
    for(int k=sector-1;k<=sector+4;k++){
        float s=float(k*interval-travelled);
        float weight=ease((s+(vr?1.f:6.f))/3.f)*ease((23.f-s)/5.f);
        if(weight<=0)continue;
        unsigned seed=unsigned(k)*731u+413u;
        float side=(k%2==0)?-1.f:1.f;
        V u=radial(s/radius),v=Z.cross(u);
        // Short bursts eject from the rail joints, outside the four lanes.
        float age=loopTime(g.clock+.47*k+.23*ionNoise(seed),1.32f);
        V rail=deck(s,side*3.16f,.101f);
        quarkBurst(m,rail,u*.37f,v*.57f,age,seed,weight,false,false,30);
        // A hot relay high on the inside of the bend sheds heavier fragments.
        if(!vr){
            float overhead=s+1.92f;
            V radialDir=radial(overhead/radius),forward=Z.cross(radialDir);
            V vent=deck(overhead,-3.46f,3.64f+.7f*ionNoise(seed+52));
            float showerAge=loopTime(g.clock+.89*k+.18*ionNoise(seed+7),1.77f);
            float heat=ease(showerAge/.045f)*(1-ease((showerAge-.19f)/.47f));
            m.block(vent-radialDir*.075f,radialDir*.095f,forward*.18f,Z*.089f,metal*.42f);
            m.plane(vent+radialDir*.026f,forward*.117f,Z*.025f,amber*(.42f+heat));
            quarkBurst(m,vent,radialDir*.51f,forward*.93f,showerAge,seed+29,weight,false,true,35);
        }
        // Cool suspended droplets. Sample different ages to hide resets.
        for(int j=0;j<(vr?8:36);j++){
            int index=(seed+j*17u)%44u;
            float t=loopTime(g.clock+4.7*ionNoise(seed+j*39u),baked::mistDuration);
            float alpha=weight*ease(t/.59f)*ease((baked::mistDuration-t)/.77f);
            float sign=j%2==0?1.f:-1.f;
            V local=pathAt(baked::mist[index],t,baked::mistDuration);
            V pos=deck(s+local.y,sign*3.f+local.x*.73f,1.92f+local.z+ionNoise(seed+j)*1.39f);
            float w=baked::mistSize[index]*.0001f;
            if(alpha>.05f)filament(m,pos-Z*w,pos+Z*w*1.9f,w,V{.71f,1.31f,1.66f}*alpha);
        }
    }
}
} // namespace helix
