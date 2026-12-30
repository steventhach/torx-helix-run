#pragma once
#include "HelixPose.h"
#include "HelixParticles.h"
namespace helix {
inline void chevron(Geo& m,V p,V side,float sign,V color,float w){
    V a=p+Z*(w*.29f*sign);
    for(float s:{-1.f,1.f})m.tube(a,p+side*(s*w*.55f)-Z*(w*.2f*sign),w*.078f,color,6);
}
inline void obstacle(Geo& m,const Rod& r,float d,double clock,bool vr,bool clear,float charge,float age){
    if(d>24||d<-7.3f)return;
    float a=d/radius;V u=radial(a),v=Z.cross(u);
    bool low=r.needs==Move::Jump;
    float height=low?.285f:1.273f;
    V c=low?amber:pink;
    V hub=deck(d,0,height);
    V p=hub-u*3.75f,q=hub+u*3.12f;
    if(vr&&std::abs(d)<.62f&&clear)return;
    if(!vr&&m.shadows.rods<6)m.shadows.shape[48+m.shadows.rods++]={p,.102f,q};
    m.tube(p,q,.093f,low?V{1,charge,-4}:V{1,charge,-5},16);
    m.tube(p+Z*.031f-v*.066f,q+Z*.031f-v*.066f,.009f,c*.66f);
    for(float x:{-3.1f,-1.42f,0.f,1.42f,3.1f}){
        V j=hub+u*x;
        m.tube(j-u*.088f,j+u*.088f,.138f,metal);
        m.tube(j-u*.033f,j+u*.033f,.144f,ink);
    }
    m.tube(p-u*.13f,p+u*.38f,.319f,metal,16);
    m.tube(p+u*.31f,p+u*.39f,.245f,c);
    m.tube(q,q+u*.14f,.167f,ink);
    m.tube(q+u*.14f,q+u*.168f,.118f,c);
    for(float x:{-2.17f,.71f,2.17f}){
        V plate=hub+u*x-v*.062f+Z*(low?.086f:.235f);
        if(d>1.5f||!vr){
            m.block(plate,u*.244f,v*.049f,Z*.17f,ink);
            chevron(m,plate-v*.07f,u,low?1.f:-1.f,c,.35f);
        }
    }
    if(r.kind==1){
        for(int i=0;i<28;i++){
            float t=std::fmod(float(clock*2.8)+i*.718f,1.f);
            V h=hub+u*(i*.218f-2.95f);
            m.tube(h+v*(.18f*t),h+Z*(.16f*t+.047f)+v*(.23f*t),.017f,ice*(1-.66f*t),5);
        }
    }
    if(charge>.015f){
        // Contacts fire successively from the hub. Approaching bars grow
        // outwards. Fresh return strokes run across the gaps while charged.

        constexpr float pin[]={-3.1f,-1.42f,0.f,1.42f,3.1f};
        for(float x:pin){
            V j=hub+u*x;
            m.tube(j-u*.021f,j+u*.021f,.149f,V{.15f,1.8f,5.4f}*charge,12);
        }
        for(int contact=0;contact<5;contact++){
            if(vr&&contact!=0&&contact!=4)continue;
            float ignition=.042f*std::abs(contact-2);
            quarkBurst(m,hub+u*pin[contact]+Z*.077f,u*.35f,v*.29f,
                       (age-ignition)*1.79f,unsigned(r.number*13+contact*71),charge,true,false,10);
        }
        for(int k=0;k<4;k++){
            int src=k<2?k+1:k,dst=k<2?k:k+1;
            float delay=src==2?0.f:.067f;

            unsigned seed=unsigned(r.number)*17u+unsigned(k)*59u;
            for(int row=0;row<(vr?1:2);row++){
                V normal=Z*(row?-.13f:.147f)-v*.114f;
                V from=hub+u*pin[src]+normal;
                V to=hub+u*pin[dst]+normal;
                discharge(m,from,to,age-delay-row*.028f,.059f,charge,seed+row*127u,
                          row?.009f:.015f,row?.061f:.102f,vr?9:20);
            }
        }
    }
}
inline void inscription(Geo& m, V anchor,const char* str,float h,V col){
    // Stroke letters stay in world space and remain binocular in VR.
    static const char* letters="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-";
    static const uint16_t rows[]={
        075557,026227,071747,071717,055711,074717,074757,071111,075757,075717,
        025755,065656,074447,065556,074747,074744,074557,055755,072227,011157,
        055655,044447,057755,075555,025552,075744,075573,075765,074717,072222,
        055557,055552,055775,055255,055222,071247,000700};
    int width=0;while(str[width])width++;
    float u=h*.2f;
    for(int i=0;i<width;i++){
        int j=0;while(letters[j]&&letters[j]!=str[i])j++;if(!letters[j])continue;
        for(int y=0;y<5;y++)for(int x=0;x<3;x++)if(rows[j]&(1<<(14-y*3-x)))
            m.plane(anchor+X*((i*4+x-width*2+1)*u)+Z*((2-y)*u),X*(u*.46f),Z*(u*.46f),col);
    }
}
inline void visor(Geo& m,const Game& g){
    V p={lane[0],2.9f,1.64f};
    if(g.phase==Phase::Race||g.phase==Phase::Countdown){
        int score=g.run[0].points;
        char msg[6]={'0','0','0','0','0',0};for(int i=4;i>=0;i--){msg[i]=char('0'+score%10);score/=10;}
        inscription(m,{lane[0]+.34f,2.38f,2.21f},msg,.083f,ice);
        if(!g.run[0].alive())inscription(m,p,"OUT    Y RETRY",.124f,amber);
        return;
    }
    m.box(p+Y*.036f,{1.39f,.019f,.736f},ink);
    bool hang=g.phase==Phase::Hangar,paused=g.phase==Phase::Paused;
    inscription(m,p+Z*.51f,hang?"HELIX RUN":paused?"PAUSED":g.rank(0)==1?"TOP RANK":"RUN OVER",.19f,silver*1.5f);
    static const char* labels[]={"SEVEN","GV","GOOSE-BLACK","JICE","XTINA"};
    inscription(m,p+Z*.218f,labels[g.chosen],.133f,suitGlow(g.chosen));
    if(hang)inscription(m,p+Z*.039f,g.mode==Mode::Knockout?"KNOCKOUT":g.mode==Mode::Solo?"SOLO":"PRACTICE",.107f,ice);
    else{
        int score=g.run[0].points;char msg[6]={'0','0','0','0','0',0};
        for(int j=4;j>=0;--j){msg[j]=char('0'+score%10);score/=10;}
        inscription(m,p+Z*.037f,msg,.108f,ice);
    }
    inscription(m,p-Z*.208f,hang?"X MODE    Y RUNNER":paused?"X RESUME   B MENU":"A RETRY   B MENU",.11f,silver);
    inscription(m,p-Z*.48f,hang?"A START":"A JUMP    B DUCK",.139f,amber);
}
inline float railPhase(float s,float time,float side){
    float phase=s/8.f-time*1.25f+(side>0?.38f:0.f);
    return phase-std::floor(phase);
}
inline void animatedRails(Geo& m,const Game& g){
    const float step=tau*radius/(m.lite?72.f:132.f);
    const float clock=float(std::fmod(g.now,60.));
    for(int i=int(-8/step);i<int(26/step);++i){
        float start=(float(i)+.111f)*step;
        float end=(float(i)+.889f)*step;
        float middle=(start+end)*.5f;
        for(float side:{-1.f,1.f}){
            float phase=railPhase(middle,clock,side);
            float pulse=ease((phase-.06f)/.15f)*(1-ease((phase-.38f)/.13f));
            if(pulse<.015f)continue;
            V sweep=blend({3.6f,1.37f,.19f},{.29f,2.08f,4.4f},ease((phase-.19f)/.105f));
            sweep=blend(sweep,{1.13f,3.45f,.68f},ease((phase-.34f)/.075f));
            V color=blend({1.23f,.24f,.015f},sweep,pulse);
            float x=side*3.12f;
            m.panel(deck(start,x-.030f,.019f),deck(start,x+.030f,.019f),
                    deck(end,x+.030f,.019f),deck(end,x-.030f,.019f),color);
            // The side lens sits just outside the glass tube, between the metal collars.
            float outside=x+.244f*side;
            m.panel(deck(start,outside,-.143f),deck(end,outside,-.143f),
                    deck(end,outside,-.095f),deck(start,outside,-.095f),color*.85f);
        }
    }
}
inline void dynamicScene(Geo& m,const Game& g,bool vr=false){
    m.clear();
    const auto& you=g.run[0];
    float reference=g.originShift(vr);
    double travelled=g.viewDistance(vr);
    mapParticles(m,g,vr);
    animatedRails(m,g);
    float offset=float(std::fmod(travelled,2.));
    for(int i=-5;i<=12;i++){
        float s=i*2.f-offset;
        V u=radial(s/radius),v=(Z.cross(u)+Z*rise).unit();
        V p=deck(s,0,.009f);
        m.plane(p,u*3.1f,v*.019f,ink*.38f);
        for(float side:{-1.f,1.f}){
            if(!vr&&g.surge()>.01f){
                float strength=g.surge();
                V streak=V{4.7f,1.75f,.32f}*strength;
                V h=p+u*(side*3.11f)+Z*.043f;
                m.tube(h-v*.41f,h+v*.41f,.022f,streak,5);
                m.tube(h-u*side*.143f+Z*.028f,h-u*side*.143f+v*.48f+Z*.028f,.009f,ice*(3*strength),4);
            }
            m.plane(p+u*(side*2.976f)+Z*.006f,u*.029f,v*.29f,ice*.73f);
            for(int j=0;j<6;j++)m.plane(p+u*(side*2.765f)+Z*.014f+v*(j*.147f),u*.072f+v*.044f,v*.029f,{.42f,.097f,.041f});
        }
        for(float x:{-1.42f,0.f,1.42f})m.plane(p+u*x+Z*.004f,u*.014f,v*.19f,ice*.74f);
    }
    for(int i=0;i<g.count();++i){
        const Runner& r=g.run[i];
        float position=reference-r.setback(g.now);
        if(r.alive()){
            V marker=r.shock(g.now)>0?V{.09f,1.3f,3.7f}:g.now-r.struck<.26?red:suitGlow(r.suit);
            V center=deck(position,lane[i],.029f);
            float f=i==0?.47f:.348f;
            if(!vr||i!=0){
                // The wet floor carries soft contact shading. Mark only the local lane.
                if(!m.lite&&r.air(g.now)<.12f&&r.low(g.now)<.4f){
                    for(int j=0;j<21;j++){
                        float age=std::fmod(float(g.now*2.8)+i*.17f+.683f*j,1.f);
                        float dx=.105f*std::sin(7.39f*j+i);
                        V origin=deck(position-.19f-.76f*age,lane[i]+dx+age*dx,.04f+.104f*(j%3)*4*age*(1-age));
                        m.tube(origin,origin+V{.002f,.021f,.008f},.0041f,j%11?ice*.51f:amber*.51f,4);
                    }
                }
                for(int j=0;j<24;j++){
                    if(i!=0||j%6>=3)continue;
                    V a=radial(tau*j/24)*f,b=radial(tau*(j+1)/24)*f;
                    m.tube(center+a+Z*(a.y*rise),center+b+Z*(b.y*rise),i?.008f:.018f,marker*.62f,5);
                }
            }
            if(i==0&&!g.firstPerson&&!vr){
                V tag=center-Y*.66f;
                for(float side:{-1.f,1.f})m.tube(tag-Z*.04f,tag+X*(side*.188f)-Y*.16f-Z*.06f,.028f,jade,6);
            }
        }
        runner(m,g,i,i==0&&(g.firstPerson||vr),reference);
        float t=float(g.now-r.struck);
        if(r.electricHit&&t>=0&&t<.57f&&!vr&&!(i==0&&g.firstPerson)){
            unsigned seed=unsigned(r.hits*47+i*79);
            // Stretch the arc between the receding bar and the contact point.
            if(t<.22f){
                float rodAt=float(Game::travel(r.struck)-(r.hits-1)*Runner::loss-travelled);
                float h=r.hitLow?.285f:1.273f;
                V contact=deck(rodAt,lane[i],h);
                V body=deck(position,lane[i]+.065f,h+.21f*r.air(g.now));
                discharge(m,contact,body,t,.033f,1-ease((t-.11f)/.11f),seed,.017f,.095f,12);
            }
            // Low hits reach the wet surface sooner than a shoulder strike.
            float groundAge=t-(r.hitLow?.047f:.259f);
            if(groundAge>0&&groundAge<.30f&&r.air(g.now)<.08f){
                for(int j=0;j<3;j++){
                    float theta=2.094f*j+ionNoise(seed)*.95f;
                    float dx=.57f*std::cos(theta),dy=.59f*std::sin(theta);
                    V start=deck(position,lane[i],.066f);
                    V end=deck(position+dy,lane[i]+dx,.052f);
                    discharge(m,start,end,groundAge-j*.016f,.109f,1-ease((groundAge-.123f)/.177f),seed+23+j,.010f,.05f,10);
                }
            }
        }
        if(t>=0&&t<.57f&&!(vr&&i==0)){
            float h=r.electricHit?(r.hitLow?.285f:1.273f):.58f;
            // Keep fragments at the collision point as the runner gets pushed back.
            float impact=float(Game::travel(r.struck)-(r.hits-1)*Runner::loss-travelled);
            V u=radial(impact/radius);
            quarkBurst(m,deck(impact,lane[i],h),u*.69f,Z.cross(u)*.47f,t*1.52f,
                       unsigned(r.hits*193+i*41),1-ease((t-.19f)/.38f),r.electricHit,false,38);
        }
    }
    if(g.phase!=Phase::Hangar){
        for(const auto& r:g.gates){
            Rod local=r;local.at=Game::crossing(r,you.hits);
            obstacle(m,r,float(r.mark-travelled),g.clock,vr,you.avoids(local),g.charge(r),g.chargeAge(r));
        }
        for(int i=0;i<2&&i<g.passed;i++)if(g.phase!=Phase::Finish||i!=0)
            obstacle(m,g.past[i],float(g.past[i].mark-travelled),g.clock,vr,g.now-you.scored<.35,g.charge(g.past[i]),g.chargeAge(g.past[i]));
    }
    if(vr){
        visor(m,g);
        if(g.phase!=Phase::Countdown&&g.phase!=Phase::Race)return;
        V p={lane[0]-.26f,2.38f,2.19f};V axis=V{1,.11f,0}.unit();
        for(int i=0;i<7;i++)m.block(p+axis*((i-3)*.094f),axis*.04f,Y*.011f,Z*.014f,i<7-you.hits?jade:red*.39f);
        if(g.phase==Phase::Race){
            bool jump=g.target().needs==Move::Jump;
            chevron(m,p+Z*.157f,axis,jump?1.f:-1.f,jump?amber:pink,.212f);
        }else if(g.phase==Phase::Countdown){
            for(int n=0;n<int(std::ceil(-g.now));++n)m.oval(p+axis*((n-1)*.112f)+Z*.13f,.031f,.032f,.031f,ice);
        }
    }
}
} // namespace helix
