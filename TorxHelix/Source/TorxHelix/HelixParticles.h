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
    if(width<.00055f||span.dot(span)<.000001f)return;
    V axis=span.unit();
    V x=axis.cross(std::abs(axis.z)>.88f?Y:Z).unit(),y=axis.cross(x);
    auto strip=[&](V direction,V normal){
        auto index=m.size();
        V w=direction*width;
        m.add(tail-w*.16f,normal,color*tailGlow);
        m.add(tail+w*.16f,normal,color*tailGlow);
        m.add(head+w,normal,color);
        m.add(head-w,normal,color);
        m.face(index,index+1,index+2,index+3);
    };
    strip(x,y);strip(y,x);
}
struct SparkDeck {
    V origin,grade;
    explicit SparkDeck(V source){
        V radial=source+X*radius;
        float squared=radial.x*radial.x+radial.y*radial.y;
        origin={source.x,source.y,std::atan2(radial.y,radial.x)*radius*rise+.02f};
        grade=Z.cross({radial.x,radial.y,0})*(radius*rise/(std::max)(1.f,squared));
    }
    float height(V p)const{return origin.z+grade.dot(p-origin);}
    bool contains(V p)const{
        float x=p.x+radius;
        float distance=x*x+p.y*p.y;
        return distance>(radius-3.13f)*(radius-3.13f)&&distance<(radius+3.13f)*(radius+3.13f);
    }
};
// Two inelastic hops followed by a short slide. Sample by age so extra render
// passes and pausing cannot change collision timing.
inline V emberRebound(const SparkDeck& deck,V contact,V incoming,float elapsed){
    constexpr float gravity=9.81f;
    V horizontal={incoming.x,incoming.y,0};
    float lift=(std::min)(1.4f,(std::max)(.18f,-(incoming.z-deck.grade.dot(horizontal))*.29f));
    float height=0;
    for(int hop=0;hop<2;++hop){
        horizontal=horizontal*.59f;
        float duration=2*lift/gravity;
        if(elapsed<=duration){
            contact=contact+horizontal*elapsed;
            height=elapsed*(lift-.5f*gravity*elapsed);
            elapsed=0;
            break;
        }
        contact=contact+horizontal*duration;
        elapsed-=duration;
        lift*=.33f;
    }
    contact=contact+horizontal*(.092f*ease(elapsed/.185f));
    contact.z=deck.height(contact)+height;
    return contact;
}
inline void addDeckFlash(Geo& mesh,V p,float energy){
    if(mesh.lite||std::abs(energy)<.027f)return;
    if(mesh.deckFlashCount<deckFlashLimit){
        mesh.deckFlashes[mesh.deckFlashCount++]={p,energy};
        return;
    }
    int weakest=0;
    for(int i=1;i<deckFlashLimit;++i)
        if(std::abs(mesh.deckFlashes[i].energy)<std::abs(mesh.deckFlashes[weakest].energy))weakest=i;
    if(std::abs(energy)>std::abs(mesh.deckFlashes[weakest].energy))mesh.deckFlashes[weakest]={p,energy};
}
inline void quarkBurst(Geo& m,V source,V across,V along,float age,unsigned seed,
                       float intensity,bool electric,bool falling,int count){
    if(intensity<=.015f||age<0||age>1.48f)return;
    const int budget=m.lite?count/3:count;
    const SparkDeck floor(source);
    const float flash=ease(age/.016f)*(1-ease((age-.038f)/.10f));
    if(source.z-floor.origin.z<2.25f)
        addDeckFlash(m,floor.origin,(electric?-1.f:1.f)*flash*intensity*.83f);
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
        V head=point(time);
        float collisionAge=time+1;
        V contact{},incoming{};
        if(head.z<floor.height(head)){
            if(m.lite||j%3==2||head.z<floor.height(head)-2.1f)continue;
            // Find the down-crossing on the baked arc, then take over with native gravity.
            float a=0,b=time;
            for(int step=0;step<7;step++){
                float t=(a+b)*.5f;
                V probe=point(t);
                if(probe.z<floor.height(probe))b=t;else a=t;
            }
            contact=point(b);
            if(!floor.contains(contact))continue;
            collisionAge=b;
            incoming=(point(b+.01f)-point(b-.01f))*50.f;
            contact.z=floor.height(contact);
            float after=time-collisionAge;
            if(after>.29f)continue;
            head=emberRebound(floor,contact,incoming,after);
            if(!floor.contains(head))continue;
            if(j%5==0)addDeckFlash(m,contact,(electric?-.47f:.47f)*intensity*(1-ease(after/.052f)));
        }
        bool bounced=collisionAge<=time;
        float ageFraction=sat(time/life);
        float brightness=intensity*ease(time/.012f)*(1-ease((ageFraction-.17f)/.83f));
        if(bounced)brightness=intensity*(.19f+.36f*brightness)*(1-ease((time-collisionAge)/.29f));
        float glint=.86f+.14f*ionNoise(key+5u+unsigned(time*38.f));
        V white=electric?V{3.6f,6.9f,11.f}:V{12.f,8.2f,4.7f};
        V ember=electric?V{.11f,.53f,1.63f}:V{3.1f,.52f,.081f};
        float cooling=bounced?.66f+.34f*ease((time-collisionAge)/.14f):ease(ageFraction*1.71f);
        V hot=blend(white,ember,cooling)*(brightness*glint);
        if(brightness<.025f)continue;
        const int sections=m.lite||bounced?1:3;
        float exposure=bounced?.032f:falling?.064f:.055f;
        auto trailPoint=[&](float t){
            if(t>=collisionAge)return emberRebound(floor,contact,incoming,t-collisionAge);
            return point(t);
        };
        for(int n=sections;n>0;--n){
            float back=float(n)/sections;
            float front=float(n-1)/sections;
            V tail=trailPoint(time-exposure*back),tip=trailPoint(time-exposure*front);
            float power=1-front*.83f;
            filament(m,tail,tip,width*(bounced?.31f:.43f)*power,hot*power,.49f);
        }
        if(!m.lite&&!bounced&&j%4==0){
            V nearTip=point(time-.009f);
            filament(m,nearTip,head,width*.28f,white*(brightness*1.13f),.52f);
        }
        if(!m.lite&&j%7==4&&time>.07f&&time<.29f&&!bounced){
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
