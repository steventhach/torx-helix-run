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
inline void filament(Geo& m,V tail,V head,float width,V color,float tailGlow=.18f){
    V span=head-tail;
    if(width<.001f||span.dot(span)<.000001f)return;
    V axis=span.unit();
    V x=axis.cross(std::abs(axis.z)>.88f?Y:Z).unit(),y=axis.cross(x);
    auto strip=[&](V direction,V normal){
        auto index=m.size();
        V w=direction*width;
        m.add(tail-w*.16f,normal,color*tailGlow);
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
        float life=duration*(.62f+ionNoise(key+1)*.25f);
        if(time<=0||time>=life)continue;
        float width=(falling?baked::showerSize[index]:baked::sparkSize[index])*.0001f;
        auto point=[&](float age){
            V p=falling?pathAt(baked::shower[index],age,duration):pathAt(baked::spark[index],age,duration);
            return source+across*p.x+along*p.y+Z*p.z;
        };
        auto deckDepth=[](V p){
            V radial=p+X*radius;
            float fromEdge=radial.x*radial.x+radial.y*radial.y;
            if(fromEdge<(radius-3.1f)*(radius-3.1f)||fromEdge>(radius+3.1f)*(radius+3.1f))return 0.f;
            return (std::max)(0.f, std::atan2(radial.y,radial.x)*radius*rise+.023f-p.z);
        };
        V head=point(time);
        float depth=deckDepth(head);
        if(depth>.32f)continue;
        const float ageFraction=sat(time/life);
        float brightness=intensity*ease(time/.012f)*(1-ease((ageFraction-.18f)/.82f))*(1-ease(depth/.32f));
        float glint=.79f+.21f*ionNoise(key+5u+unsigned(time*43.f));
        V white=electric?V{2.4f,5.5f,10.f}:V{10.2f,6.7f,2.86f};
        V ember=electric?V{.04f,.48f,1.95f}:V{3.28f,.39f,.035f};
        V hot=blend(white,ember,ease(ageFraction*1.63f))*(brightness*glint);
        if(brightness<.025f)continue;
        const int sections=m.lite?1:3;
        float exposure=falling?.069f:.052f;
        for(int n=sections;n>0;--n){
            float back=float(n)/sections;
            float front=float(n-1)/sections;
            V tail=point(time-exposure*back),tip=point(time-exposure*front);
            float floorTail=deckDepth(tail),floorTip=deckDepth(tip);
            if(floorTip>.32f||floorTail>.32f)continue;
            tail.z+=floorTail*1.18f;tip.z+=floorTip*1.18f;
            float power=1-front*.79f;
            filament(m,tail,tip,width*.67f*power,hot*power,.63f);
        }
        if(!m.lite&&j%7==4&&time>.07f&&time<.29f&&depth==0){
            float t=time-.07f;
            float side=ionNoise(key+13u);
            V root=point(time-.027f);
            V end=root+(across*(.22f+side)+along*.41f)*t*1.38f-Z*(4.9f*t*t);
            filament(m,blend(root,end,.52f),end,width*.35f,hot*.61f);
        }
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
