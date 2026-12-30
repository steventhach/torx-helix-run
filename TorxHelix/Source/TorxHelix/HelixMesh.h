#pragma once
#include "HelixCore.h"
#include <vector>
#include <initializer_list>
namespace helix {
struct V {
    float x=0,y=0,z=0;
    V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};}
    constexpr V operator*(float k)const{return{x*k,y*k,z*k};}
    float dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    V cross(V b)const{return{y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    float length()const{return std::sqrt(dot(*this));}
    V unit()const{return (*this)*(1.f/(length()+1.e-8f));}
};
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
constexpr V ink{.013f,.023f,.042f}, metal{.135f,.206f,.264f}, silver{.46f,.55f,.64f},
            ice{.31f,.74f,.82f}, amber{2.92f,.89f,.126f}, pink{.71f,1.32f,1.49f},
            jade{.032f,.68f,.59f},blue{.095f,.23f,.66f},red{3.3f,.05f,.06f};
inline V suitGlow(int n){constexpr V glows[]={{.44f,.22f,1.f},{.22f,.49f,1.f},{.024f,.91f,.83f},{1.f,.12f,.53f},{1.f,.7f,.28f}};return glows[n%5];}
inline V blend(V a,V b,float w){return a+(b-a)*w;}
struct Vert { V pos, normal, rgb; };
struct Band {float t,r;};
// These persist between draw calls, independently of the rules and collision clock.
struct Drape {
    static constexpr int columns=11, rows=15;
    struct Particle {V p,prev;};
    Particle panel[rows][columns]{},lock[11]{};
    double last=-100;int suit=-1,round=-1;
    float wrinkle=0,velocity=0;
    struct Stitch {float displacement=0,speed=0;};
    static constexpr int around=24,levels=9;
    Stitch weave[levels][around]{};
    float fabric(float angle,float t)const{
        int j=(std::min)(levels-1,int(sat((t-.18f)/.28f)*(levels-1)+.5f));
        float pos=(angle/tau+1)*around;
        int k=int(pos)%around;
        return mix(weave[j][k].displacement,weave[j][(k+1)%around].displacement,pos-int(pos));
    }
};
struct Expression {
    float left=0,right=0,jaw=0,brow=0,smile=0,squint=0;
};
// The Windows shader traces the key light against the animated pose.
// Each lane gets a fixed block of 12 capsules. Six further slots cover rods.
struct Occluder { V a;float width=0;V b;float pad=0; };
struct OcclusionScene {
    Occluder shape[54]{};
    int rods=0;
};
struct DeckFlash {V position;float energy=0;};
constexpr int deckFlashLimit=6;
struct Geo {
    OcclusionScene shadows;
    DeckFlash deckFlashes[deckFlashLimit]{};
    int deckFlashCount=0;
    Drape drape[4];
    Expression control{};
    bool manual=false,portrait=false;
    V focus{};
    std::vector<Vert> vertices;
    std::vector<uint32_t> indices;
    bool lite=false;
    void clear(){vertices.clear();indices.clear();shadows=OcclusionScene{};deckFlashCount=0;}
    uint32_t size()const{return uint32_t(vertices.size());}
    void add(V p,V n,V c){vertices.push_back({p,n,c});}
    void face(uint32_t a,uint32_t b,uint32_t c,uint32_t d){
        indices.push_back(a);indices.push_back(b);indices.push_back(c);
        indices.push_back(a);indices.push_back(c);indices.push_back(d);
    }
    void panel(V a,V b,V c,V d,V col){
        auto s=size();V n=(b-a).cross(d-a).unit();
        add(a,n,col);add(b,n,col);add(c,n,col);add(d,n,col);face(s,s+1,s+2,s+3);
    }
    void plane(V p,V w,V h,V c){panel(p-w-h,p+w-h,p+w+h,p-w+h,c);}
    void block(V p,V w,V h,V d,V c){
        plane(p+d,w,h,c);plane(p-d,h,w,c);
        plane(p+w,h,d,c);plane(p-w,d,h,c);
        plane(p+h,d,w,c);plane(p-h,w,d,c);
    }
    void box(V p,V half,V c){block(p,X*half.x,Y*half.y,Z*half.z,c);}
    // Loft elliptical cross sections along a bone or pipe with smooth per-ring normals.
    void lathe(V a,V b,float rx,float ry,V col,std::initializer_list<Band> rings,int n,V ref=X){
        V axis=b-a;float len=axis.length();
        if(len<.00001f)return;
        V f=axis*(1/len);
        if(std::abs(f.dot(ref))>.985f)ref=std::abs(f.z)<.8f?Z:Y;
        V v=f.cross(ref).unit(),u=v.cross(f);
        const Band* start=rings.begin();
        float ang=tau/float(n),cs=std::cos(ang),sn=std::sin(ang);
        for(auto r=start;r!=rings.end();++r){
            auto l=r==start?r:r-1, h=r+1==rings.end()?r:r+1;
            float slope=(l->r-h->r)/((h->t-l->t)*len+.000001f);
            V p=a+axis*r->t;float x=1,y=0;
            auto s=size();
            for(int i=0;i<n;++i){
                V radial=u*(rx*x)+v*(ry*y);
                V norm=(u*(x/rx)+v*(y/ry)+f*slope).unit();
                add(p+radial*r->r,norm,col);
                float t=x*cs-y*sn;y=x*sn+y*cs;x=t;
                if(r!=start){uint32_t k=s+i,j=s+(i+1)%n;face(k-n,j-n,j,k);}
            }
        }
    }
    void tube(V a,V b,float r,V c,int n=10){
        lathe(a,b,r,r,c,{{0,0},{0,1},{1,1},{1,0}},lite?6:n);
    }
    void oval(V p,float w,float d,float h,V c,V up=Z,V side=X){
        if(lite)lathe(p-up*h,p+up*h,w,d,c,{{0,0},{.21f,.82f},{.5f,1},{.79f,.82f},{1,0}},7,side);
        else lathe(p-up*h,p+up*h,w,d,c,{{0,0},{.07f,.515f},{.25f,.866f},{.5f,1},{.75f,.866f},{.93f,.515f},{1,0}},12,side);
    }
    void joint(V a,V b,float width,float depth,V color){
        lathe(a,b,width,depth,color,{{0,.48f},{.11f,.86f},{.3f,1},{.62f,.88f},{.87f,.63f},{1,.51f}},lite?7:12);
    }
};
// Deterministic leaders and return strokes. Sampling by simulation time keeps
// the path still on pause and independent of display refresh or stereo eye.
inline float ionNoise(unsigned key){
    key^=key>>16;key*=0x7feb352du;key^=key>>15;key*=0x846ca68bu;key^=key>>16;
    return float(key>>8)*(2.f/16777216.f)-1.f;
}
inline void discharge(Geo& m,V a,V b,float age,float duration,float strength,
                      unsigned seed,float width,float spread,int segments){
    if(age<=0||strength<.025f)return;
    V line=b-a,axis=line.unit();
    V side=axis.cross(std::abs(axis.z)<.89f?Z:X).unit(),up=side.cross(axis);
    const float tick=age*19.f;
    unsigned frame=unsigned(tick);
    float transition=ease((tick-frame-.42f)*1.8f);
    auto noise=[&](unsigned k){
        unsigned n=seed*8191u+frame*1193u+k*37u;
        return mix(ionNoise(n),ionNoise(n+1193u),transition);
    };
    // Growth front, then a sequence of fast moving bright patches on the
    // conducting channel. Trail intensity stays low between strokes.
    float head=sat(age/duration);
    float cycle=(age-duration)/(.128f+.04f*(1+ionNoise(seed)));
    float cursor=(cycle-std::floor(cycle))*1.55f-.27f;
    float strike=1-ease(std::abs(age-duration)/.053f);
    V prev=a;
    V tip=b;
    for(int j=1;j<=segments;j++){
        float f=(std::min)(head,float(j)/segments);
        float extent=spread*(4*f*(1-f));

        V bend=side*ionNoise(seed+11u)+up*ionNoise(seed+17u);
        V kink=side*noise(3*j)+up*noise(3*j+1);
        V p=a+line*f+(bend*.52f+kink*.79f)*extent;
        float hot=(std::max)(strike,1-ease(std::abs(f-cursor)/.27f));
        if(head<1)hot=(std::max)(hot,ease(1-(head-f)*9));
        float power=strength*(.54f+.13f*noise(3*j+2)+.85f*hot);
        V color=blend({.28f,1.65f,5.8f},{5.7f,8.2f,11.6f},hot)*power;
        float core=width*(.57f+.40f*hot)*strength;
        m.lathe(prev,p,core,core,color,{{0,1},{1,.86f}},4);

        if(!m.lite&&(j+(seed%4))%4==1&&f<.91f){
            // Secondary leaders grow outward from junctions with their own
            // direction and delay. Their tips lose both width and energy.
            float grow=ease((age-duration*f-.008f)/.052f);
            if(grow>.03f){
                unsigned forkSeed=seed*37u+j*11u;
                float direction=ionNoise(forkSeed)>0?1.f:-1.f;
                float reach=spread*(1.7f+ionNoise(forkSeed+1u)*.83f)*grow;
                V drift=side*direction+up*ionNoise(forkSeed+2u)+axis*.58f;
                V elbow=p+drift*(reach*.37f)+up*(noise(4*j+28)*reach*.22f);
                V node=p+drift*(reach*.68f)+axis*(reach*.24f);
                V end=p+drift*reach+axis*(ionNoise(forkSeed+3u)*reach*.49f);
                V branch=blend({.23f,1.24f,5.5f},{.72f,2.9f,7.2f},hot)*power;
                m.lathe(p,elbow,core*.61f,core*.61f,branch,{{0,1},{1,.79f}},4);
                m.lathe(elbow,node,core*.48f,core*.48f,branch*.82f,{{0,1},{1,.79f}},4);
                m.lathe(node,end,core*.38f,core*.38f,branch*.56f,{{0,1},{1,.22f}},4);
                if(hot>.22f){
                    V streamer=node+(drift*.38f-axis*.74f+up*.25f)*reach;
                    m.lathe(node,streamer,core*.29f,core*.29f,branch*.54f,{{0,1},{1,.18f}},4);
                }
            }
        }
        prev=tip=p;
        if(f>=head)break;
    }
    if(!m.lite&&strike>.16f){
        float bead=width*(.85f+strike*.65f);
        m.oval(tip,bead,bead,bead,V{4.5f,7.9f,13.f}*(strength*strike));
    }
}
constexpr float radius=10.25f, rise=.12f;
inline V radial(float a){return {std::cos(a),std::sin(a),0};}
inline V arc(float angle,float r,float h){return radial(angle)*r-X*radius+Z*h;}
inline V deck(float s,float x=0,float z=0){return arc(s/radius,radius+x,s*rise+z);}
inline void buildHall(Geo& m,bool filteredDividers=false){
    const bool lite=m.lite;
    const int n=lite?72:132;
    // Helical deck, continuous slope, exposed underside and conduits.
    for(int i=-n;i<n*5/4;++i){
        float a=tau*radius*i/n,b=tau*radius*(i+1)/n;
        auto stripe=[&](float l,float r,float z,V c){
            m.panel(deck(a,l,z),deck(a,r,z),deck(b,r,z),deck(b,l,z),c);
        };
        stripe(-3.14f,3.14f,0,{.028f,.039f,-1.f});
        stripe(3.14f,-3.14f,-.26f,ink);
        for(float side:{-1.f,1.f}){
            float x=3.12f*side;
            m.panel(deck(a,x,0),deck(a,x,-.26f),deck(b,x,-.26f),deck(b,x,0),metal);
            stripe(x-.135f,x+.135f,.004f,metal*.6f);
            stripe(x-.018f,x+.018f,.009f,metal*.51f);
            stripe(x*.925f-.012f,x*.925f+.012f,.006f,metal);
            // Recessed amber light pipe, dark socket and protective lip on both fascias.
            float lip=x+side*.113f;
            V A=deck(a,lip,-.119f),B=deck(b,lip,-.119f);
            V run=B-A;
            m.lathe(A,B,.103f,.099f,ink,{{0,1},{1,1}},6,Z);
            V offset=radial((a+b)*.5f/radius)*(.058f*side);
            m.tube(A+offset+run*.092f,B+offset-run*.092f,.071f,{1.16f,.29f,.022f},lite?6:10);
            m.tube(A-run*.088f+offset,B-run*.912f+offset,.091f,metal*.64f,8);
            m.lathe(deck(a,lip,.001f),deck(b,lip,.001f),.034f,.034f,metal,{{0,1},{1,1}},6);
            m.lathe(deck(a,lip,-.236f),deck(b,lip,-.236f),.036f,.036f,metal*.65f,{{0,1},{1,1}},6);
            if(!lite){
                // Inset crown gives the pipe a visible face from the chase camera.
                m.panel(deck(a,x-.052f,.012f),deck(a,x+.052f,.012f),deck(b,x+.052f,.012f),deck(b,x-.052f,.012f),ink);
                float c=a+(b-a)*.105f,d=b-(b-a)*.105f;
                m.panel(deck(c,x-.033f,.016f),deck(c,x+.033f,.016f),deck(d,x+.033f,.016f),deck(d,x-.033f,.016f),{1.1f,.26f,.025f});
            }
        }
        if(!lite&&i%4==0){
            m.tube(deck(a,-3,-.45f),deck(a,3,-.45f),.125f,metal*.48f,6);
            m.tube(deck(a,-3,-1.1f),deck(a,1,-.4f),.103f,ink,6);
        }
        if(!filteredDividers)for(float x:{-1.42f,0.f,1.42f})stripe(x-.013f,x+.013f,.004f,{.095f,.127f,.14f});
    }
    // Two cylindrical texture projections. Each vertex carries a material ID in the blue field.
    const int inner=40;
    for(int i=0;i<inner;i++){
        float a=tau*i/inner,b=tau*(i+1)/inner;
        V u=radial(a),v=Z.cross(u),p=arc(a,6.67f,0);
        m.panel(arc(a,6.63f,-20),arc(b,6.63f,-20),arc(b,6.63f,20),arc(a,6.63f,20),{0,0,-2});
        m.block(p,u*.053f,v*.047f,Z*20,metal*.32f);
        if(i%3==0){
            for(float lateral:{-.13f,0.f,.13f}){
                V offset=v*lateral;
                V last=p+offset+u*.145f-Z*15;
                for(int j=-14;j<=14;++j){
                    V cur=p+offset+u*(.135f+.067f*std::sin(j*.71f))+Z*float(j)+v*(.2f*std::sin(j*.47f+i));
                    m.tube(last,cur,.051f,lateral==0?metal*.31f:ink*.94f,8);
                    if(j%2==0)m.tube(cur-Z*.066f,cur+Z*.066f,.063f,metal,8);
                    last=cur;
                }
            }
        }
        for(int j=-3;j<=3;j++){
            V pos=p+Z*(j*3.24f+1.4f);
            m.block(pos+u*.081f,u*.093f,v*.103f,Z*.178f,metal*.32f);
            m.plane(pos+u*.179f,v*.031f,Z*.127f,(i%4?amber:ice)*.64f);
        }
    }
    for(int i=0;i<104;i++){
        float a=tau*i/104,b=tau*(i+1)/104;
        m.panel(arc(b,29,-27),arc(a,29,-27),arc(a,29,27),arc(b,29,27),{0,0,-3});
        for(float z:{-8.7f,6.3f}){
            float da=std::sin(a)*1.81f,db=std::sin(b)*1.81f;
            m.tube(arc(a,22.f,z+da),arc(b,22.f,z+db),.182f,metal*.38f,7);
            if(i%2==0)m.tube(arc(a,21.84f,z+da),arc(a+.019f,21.84f,z+da),.042f,i%4?ice:amber,6);
            if(i%8==0)m.tube(arc(a,22,z+da),arc(a,28.8f,z+da+.9f),.119f,ink,5);
        }
        if(i%9==5){
            for(int j=-1;j<=1;j++){
                V p=arc(a+.017f*j,18.7f,.32f*j);
                m.tube(p-Z*19,p+Z*22,j?.06f:.15f,ink,8);
                for(int k=-4;k<5;k++)m.tube(p+Z*(k*3.f),p+Z*(k*3.f+.21f),j?.076f:.18f,metal*.6f,8);
            }
        }
    }
}
struct Camera {V eye, target;float vfov;};
inline Camera camera(const Game& g,bool vr=false){
    float kick=vr?0.f:g.surge()*(g.firstPerson?.012f:.037f);
    float t=float(std::fmod(g.now,60.));
    V shake=V{std::sin(62*t)+.41f*std::sin(105*t),0,.82f*std::cos(78*t)}*kick;
    if(vr||g.firstPerson){
        auto& p=g.run[0];
        float h=vr?1.57f:1.57f+.64f*p.air(g.now)-.81f*p.low(g.now);
        return {V{lane[0],0,h}+shake,V{lane[0]-1.65f,8.f,h-.79f}+shake*.31f,74};
    }
    float spread=sat(g.chase.value/(6*Runner::loss));
    return {V{4.84f,-6.12f-2.28f*spread,3.29f+1.67f*spread}+shake,
            V{-.53f,1.28f+.39f*spread,1.02f-.12f*spread}+shake*.26f,48.f+3.f*spread};
}
} // namespace helix
