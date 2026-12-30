#pragma once
#include "HelixCapture.h"
#include "HelixFace.h"
#include "HelixDynamics.h"
namespace helix {
// Radii in metres. The last three values locate a horizontal strip on a turnaround.
struct Cut {float t,w,d,row,span,offset=0;};
struct Tailor {
    Geo& m;int id;float wrinkle=0;const Drape* cloth=nullptr;
    V uv(float x,float y)const{return {x/1672.f,y/941.f,-6.f-id};}
    void wrap(V a,V b,V right,float sign,float width,std::initializer_list<Cut> profile,bool flexible=true){
        constexpr float fronts[]={194,197,203,197,189},backs[]={501,507,508,484,508};
        const int count=m.lite?6:m.portrait?28:15;
        V axis=(b-a).unit(),fwd=axis.cross(right).unit(),side=fwd.cross(axis);
        float length=(b-a).length();
        for(int half=0;half<2;++half){
            bool rear=half!=0;
            float center=rear?backs[id]:fronts[id];
            if(rear&&id==2&&sign!=0)center=fronts[id];

            float dir=rear?1.f:-1.f;
            for(auto p=profile.begin();p!=profile.end();++p){
                auto lo=p==profile.begin()?p:p-1, hi=p+1==profile.end()?p:p+1;
                float scale=width/((hi->t-lo->t)*length+.00001f);
                V pivot=blend(a,b,p->t);
                for(int k=0;k<=count;++k){
                    float angle=tau*(.5f*k/count-.25f);
                    float x=std::sin(angle),y=-dir*std::cos(angle);
                    float w=p->w,d=p->d;
                    float t=p->t;
                    if(!sign&&length>.37f){
                        float pec=bell(std::abs(x),.45f,.3f)*bell(t,.71f,.126f);
                        float ribs=bell(t,.55f,.14f)*bell(std::abs(x),.7f,.27f);
                        float lats=bell(t,.70f,.18f)*bell(std::abs(x),.52f,.29f);
                        float muscle=rear?.013f*lats-.011f*bell(x,0,.13f):pec*(id>=3?.028f:.019f)+.008f*ribs;
                        muscle+=rear?.016f*bell(t,-.01f,.14f)*bell(std::abs(x),.5f,.33f):0;
                        d+=muscle;
                        w+=.009f*bell(t,.52f,.2f)+.011f*bell(t,.07f,.09f);
                        if(id>=3)w+=.024f*bell(t,0,.18f)-.011f*bell(t,.36f,.13f);
                    }else if(sign&&length>.34f){
                        if(p->row<600){
                            d+=.009f*bell(t,.56f,.24f)*bell(x,.16f*sign,.66f);
                            w+=.006f*bell(t,.66f,.23f);
                        }else if(rear)d+=.008f*bell(t,.61f,.18f)*bell(std::abs(x),.43f,.28f);
                    }else if(sign&&p->row<320)d+=.007f*bell(t,.5f,.23f);
                    if(flexible){
                        float compression=sign?bell(t,.12f,.16f):bell(t,.32f,.16f);
                        float crease=.0034f*compression*std::sin(81*t+4*x+wrinkle*2);
                        if(cloth&&!sign&&length>.37f)crease+=cloth->fabric(rear?tau*.5f-angle:angle,t);
                        w+=crease;d+=crease;
                    }
                    V v=pivot+(side*(x*w)+fwd*(y*d))*width;
                    float slope=scale*(x*x*(lo->w-hi->w)+y*y*(lo->d-hi->d));
                    V n=(side*x+fwd*y+axis*slope).unit();
                    float dx=p->offset*sign+x*p->span;
                    V st=uv(center+dir*dx,p->row);
                    if(id==2&&sign==0&&length>.37f&&p->row<196)
                        st=uv(center+dir*dx,196.f);
                    if(id==2&&sign==0&&length<.27f)
                        st=uv(508+dx,197+80*(1-t));
                    auto j=m.size();
                    m.add(v,n,st);
                    if(p!=profile.begin()&&k){
                        auto h=j-count-1;
                        if(rear)m.face(h-1,h,j,j-1);else m.face(h-1,j-1,j,h);
                    }
                }
            }
        }
    }
};
inline V knee(V hip,V ankle,float bone){
    V a=ankle-hip;
    V bend=X.cross(a).unit();
    float gap=bone*bone-.25f*a.dot(a);
    float depth=std::sqrt(.0005f+.5f*(gap+std::sqrt(gap*gap+.00007f)));
    return hip+a*.5f+bend*depth;
}
// Hand-keyed ankle trajectory, one full stride. Y reach, Z clearance and boot pitch.
// Periodic cubic interpolation keeps velocity continuous across toe-off and recovery.
inline V footCurve(float angle){
    constexpr V keys[]={
        {-.14f,.355f,-.81f},{.175f,.295f,-.49f},{.417f,.143f,-.083f},
        {.462f,.053f,.21f},{.248f,.003f,.12f},{-.05f,0,.116f},
        {-.347f,.056f,-.16f},{-.535f,.21f,-.68f},{-.56f,.397f,-1.02f},
        {-.425f,.487f,-1.09f}};
    float at=angle*10/tau;
    int k=int(std::floor(at));float u=at-k;k=(k%10+10)%10;
    V a=keys[(k+9)%10],b=keys[k],c=keys[(k+1)%10],d=keys[(k+2)%10];
    return b+(c-a)*(.5f*u)+(a*2-b*5+c*4-d)*(.5f*u*u)+(b*3-a-c*3+d)*(.5f*u*u*u);
}
inline void runner(Geo& m,const Game& g,int i,bool cockpit=false,float reference=0){
    const Runner& r=g.run[i];int id=r.suit;Tailor suit{m,id};
    float hurt=1-ease(float(g.now-r.struck)/.37f);
    const float shock=r.shock(g.now), elapsed=float(g.now-r.struck);
    // Two short contractions, then relax back into the running pose.
    const float recoil=shock*ease(elapsed/.043f)*(1-ease((elapsed-.135f)/.265f));
    const float trip=r.stumble(g.now);
    const float sideStep=(r.hits+i)%2?1.f:-1.f;
    const float catchStep=trip*std::sin((elapsed-.08f)*15.2f)*sideStep;
    const float twitch=recoil*std::sin(55.f*elapsed)*std::exp(-6.f*elapsed);
    // Route current along the posed joints before transforming the runner onto the spiral.
    auto current=[&](V start,V end,float leg,float delay,float seed){
        if(shock<=0)return;
        float path=cockpit?0.f:(r.hitLow?leg:1-leg);
        float life=elapsed-path*.246f-delay;
        unsigned key=unsigned(32+seed)+unsigned(i*97+r.hits*151);
        discharge(m,start,end,life,.067f,shock*(cockpit?.57f:1.f),key,.013f,.044f,m.lite?4:9);
    };
    float out=r.alive()?0:ease(float(g.now-r.eliminated)/.45f);
    if(out>=1)return;
    const bool gv=id==1,goose=id==2,dj=id==3,xt=id==4;
    float build=gv?1.14f:goose?1.09f:dj?.89f:xt?.92f:1;
    float track=reference-r.setback(g.now)-1.72f*out;
    Occluder* body=m.shadows.shape+12*i;
    auto first=m.size();
    V base={lane[i],0,.012f-out*1.7f};
    float age=float(g.now-r.moved);
    float air=mix(r.priorAir,r.air(g.now),ease(age/.058f));
    float low=mix(r.priorLow,r.low(g.now),ease(age/.057f));
    float tuck=ease(air),fold=low*(1-air);
    if(r.move==Move::Duck)fold=mix(r.priorLow,low,ease(age/.102f))*(1-air);
    float startPhase=float(std::fmod(Game::travel(r.moved)*.093+r.moved*(1.18+.019*id)+i*.217,1.))*tau;
    float lead=std::sin(startPhase+.72f)>=0?1.f:-1.f;
    float cycle=float(std::fmod(g.stride(i),1.))*tau;
    float phase=cycle/tau;if(phase<0)phase+=1;
    auto captured=[&](int bone){
        V run=takeRun(id,bone,phase);
        V jump=takeJump(id,bone,sat(age/.49f));
        float under=age<.115f?.42f*ease(age/.115f):.42f+.58f*ease((age-.115f)/.39f);
        if(r.holding)under=.47f+.11f*std::sin(cycle);
        return blend(blend(run,jump,tuck),takeDuck(id,bone,under),fold).unit();
    };
    float drive=std::sin(cycle),stride=mix(drive,lead,tuck);
    float landing=0;
    if(r.move==Move::Jump){
        landing=.071f*std::exp(-std::pow((age-.524f)*23,2.f))
              +.033f*std::sin(tau*.5f*sat(age/.063f));
    }
    float effort=sat((g.speed()-6.2f)/10.6f);
    float breath=.008f*std::sin(float(g.now*5.2)+id);
    float stature=dj||xt?.974f:gv?1.025f:1;
    float h=stature*(.909f-.029f*std::cos(2*cycle))-.10f*hurt-landing;
    V hip=base+V{.021f*drive*(1-low),-.086f*low,mix(h,.418f,fold)+.683f*air};
    float tilt=.29f+(.058f*effort+breath)*(1-fold)+.85f*fold+.12f*tuck-.43f*hurt+.034f*std::cos(cycle*2)+landing;
    V spine=captured(0);tilt=mix(tilt,std::atan2(spine.y,spine.z),.32f*(1-hurt));
    tilt-=.24f*recoil+.115f*twitch;
    hip.z+=.057f*recoil+.026f*twitch;
    hip.x+=.042f*twitch+.09f*catchStep;
    // Fold over the planted foot and counterbalance with the other arm.
    hip.z-=.133f*trip;
    tilt+=trip*(.62f-.31f*fold);
    hip.y+=.074f*trip;
    V up={0,std::sin(tilt),std::cos(tilt)},front={0,up.z,-up.y};
    float swivel=-.235f*stride*(1-fold)+lead*.29f*fold+.46f*catchStep;
    V right=X*std::cos(swivel)+front*std::sin(swivel);
    V neck=hip+up*(.535f*stature);
    V gold={.84f,.42f,.09f};
    auto& drape=m.drape[i];
    V tie=neck+up*.044f+Y*(.049f+.046f*fold)+Z*.211f-Y*.101f;
    dynamics(drape,g,id,neck,right,tie,fold,tuck,hurt,cycle);
    suit.wrinkle=drape.wrinkle;suit.cloth=&drape;
    if(!cockpit){
        suit.wrap(hip,neck,right,0,build,{
            {-.182f,.059f,.074f,451,20},{-.11f,.148f,.105f,437,61},
            {.01f,.176f,.121f,410,73},{.146f,.158f,.111f,377,63},
            {.21f,.147f,.11f,361,59},{.24f,.141f,.105f,352,56},{.26f,.14f,.104f,346,54},
            {.28f,.138f,.104f,341,54},{.30f,.136f,.103f,337,53},{.32f,.135f,.103f,331,53},
            {.34f,.135f,.104f,326,53},{.36f,.136f,.105f,321,54},{.38f,.139f,.106f,316,55},
            {.44f,.147f,.109f,300,57},{.59f,.175f,.124f,265,65},
            {.72f,.194f,.141f,229,73},{.84f,.207f,.123f,202,79},
            {.91f,.181f,.108f,186,68},{1,.084f,.084f,166,31},
            {1.06f,.076f,.075f,159,26}});
        // Floating hems and a raised, split jacket collar for jICE.
        if(dj){
            for(float sign:{-1.f,1.f}){
                V lateral=right*sign;
                for(int k=0;k<=14;k++){
                    float a=k*.176f-.9f;
                    float flap=1+.062f*drape.wrinkle*std::cos(a*3);
                    V radialDir=lateral*std::cos(a)-front*std::sin(a);
                    V hem=hip+up*(.44f+.014f*drape.wrinkle*std::cos(a*5))
                        +radialDir*((.136f+.022f*std::cos(a))*flap);
                    V p=neck+radialDir*.108f-up*.054f;
                    V q=neck+radialDir*(.146f*flap)+up*(.028f+.052f*std::sin(a));
                    V next=lateral*std::cos(a+.176f)-front*std::sin(a+.176f);
                    V rim=neck+next*(.146f*flap)+up*(.028f+.052f*std::sin(a+.176f));
                    m.panel(p,neck+next*.108f-up*.054f,rim,q,metal*.48f);
                    m.tube(q,rim,.004f,ink);
                    m.panel(hem,hem+(next-radialDir)*.146f,hem+(next-radialDir)*.146f+up*.048f,hem+up*.048f,ink);
                }
            }
        }
        V headUp=(Z+Y*(.079f+.325f*fold+.024f*drive+.19f*hurt-.39f*recoil+.12f*twitch+.31f*trip)).unit();
        V chin=neck+up*.041f+Y*(.046f+.041f*fold);
        V crown=chin+headUp*(goose?.244f:.249f);
        V head=blend(chin,crown,.526f);
        body[0]={hip,.15f*build,neck-up*.076f};
        body[1]={chin+headUp*.063f,.104f,crown-headUp*.066f};
        V temple=(X+Y*(.055f*std::sin(cycle-.68f)+.155f*hurt)).unit();
        V look=headUp.cross(temple).unit();temple=look.cross(headUp);
        if(i==0)m.focus=head;
        skinNeck(m,id,neck-up*.021f,chin+headUp*.082f-Y*.032f,temple);
        m.lathe(neck-up*.041f,neck+up*.021f,.081f,.079f,ink,{{0,1.13f},{.91f,1},{1,.88f},{1.01f,.71f}},32);
        m.lathe(neck+up*.016f,neck+up*.021f,.081f,.079f,xt?gold:metal*.45f,{{0,1.03f},{1,1},{1,.89f}},32);
        auto pose=m.manual?m.control:expression(g.now,id,effort,hurt,fold,air);
        sculptHead(m,id,chin,crown,temple,pose);
        hairStyle(m,id,head,headUp,temple,look,drape,cycle);
        if(!dj)for(float side:{-1.f,1.f}){
            V ear=head+temple*(side*.080f)-headUp*.026f;
            V tone=goose?V{.175f,.079f,.051f}:V{.46f,.225f,.128f};
            m.oval(ear,.013f,.018f,.031f,tone,headUp);
            m.oval(ear+temple*(side*.009f),.004f,.011f,.021f,tone*.53f,headUp);
            m.oval(ear+temple*(side*.01f)-headUp*.003f,.0035f,.006f,.01f,tone,headUp);
        }
        if(goose){
            drawCape(m,drape);
            suit.wrap(neck-up*.143f,neck+up*.066f,right,0,1,{
                {0,.13f,.119f,214,60},{.32f,.244f,.142f,178,102},
                {.66f,.173f,.137f,149,59},{1,.11f,.109f,130,45}});
        }else if(dj){
            for(float s:{-1.f,1.f}){
                V ear=head+temple*(s*.082f)-headUp*.011f;
                V outward=temple*s;
                m.lathe(ear-outward*.012f,ear+outward*.044f,.057f,.056f,ink,{{0,.74f},{.2f,1},{.46f,1},{.55f,.9f},{.89f,.94f},{1,.82f}},30,Z);
                for(int j=0;j<5;j++){
                    V p=ear+outward*(.041f+.002f*j);
                    V col[]={metal,suitGlow(3),ink,jade,ice};
                    m.tube(p,p+outward*.0023f,.047f-j*.007f,col[j],26);
                }
                for(int k=0;k<24;k++){
                    auto band=[&](int j){float a=tau*j/96;return head+outward*(.093f*std::cos(a))+headUp*(.119f*std::sin(a));};
                    V a=band(k),b=band(k+1);
                    m.panel(a-look*.018f,a+look*.018f,b+look*.018f,b-look*.018f,ink);
                    m.tube(a+look*.015f,b+look*.015f,.0023f,metal,6);
                }
            }
        }else if(xt){
            for(float s:{-1.f,1.f}){
                V ear=head+temple*(s*.094f)-headUp*.054f;
                for(int j=0;j<12;j++){
                    auto ring=[&](int k){float a=tau*k/12;return ear+look*(.012f*std::sin(a))+headUp*(.015f*std::cos(a));};
                    m.tube(ring(j),ring(j+1),.0027f,gold,5);
                }
                m.oval(ear-headUp*.018f,.006f,.005f,.008f,silver);
            }
        }
    }
    for(float s:{-1.f,1.f}){
        float swing=drive*s;
        bool ahead=s==lead;
        int bone=s<0?1:5;
        Occluder* limb=body+(s<0?2:7);
        if(!cockpit){
            V foot=footCurve(cycle+(s<0?tau*.5f:0));
            float lift=foot.y*(1+.071f*effort);
            float reach=foot.x*(1+.095f*effort);
            float pitch=foot.z;
            V socket=hip+X*(s*.096f)+Y*(s*.056f*stride);
            V ankle=base+V{s*.104f,reach,.097f+.12f*reach+lift};
            ankle.z+=.683f*air;
            ankle=blend(ankle,hip+V{s*.128f,ahead?.50f+.165f*sat(age/.49f):-.66f,ahead?-.184f-.19f*sat(age/.49f):-.446f},tuck);
            pitch=mix(pitch,ahead?.19f:-.89f,tuck);
            ankle=blend(ankle,base+V{s*.17f,ahead?.235f:-.752f,ahead?.125f:.118f},fold);
            pitch=mix(pitch,ahead?.12f:-.86f,fold);
            V measured=socket+(captured(bone)+captured(bone+1))*(.447f*stature);
            ankle.y=mix(ankle.y,measured.y,.52f-.22f*fold);
            ankle.z=mix(ankle.z,measured.z,.32f*(1-fold));
            ankle=blend(ankle,base+V{s*.185f,.14f+s*.19f,.165f+.683f*air+.07f*s},.72f*recoil);
            if(trip>0){
                float support=s*sideStep;
                float catchUp=ease((elapsed-.16f)/.215f);
                float reachTrip=support*mix(.35f,-.285f,catchUp);
                float skip=(support<0?.19f:.075f)*std::sin(tau*.5f*catchUp);
                V stumbleFoot=base+V{s*.173f,reachTrip,.105f+skip+.12f*reachTrip+.683f*air};
                ankle=blend(ankle,stumbleFoot,trip);
                pitch=mix(pitch,support>0?.11f:-.51f,trip);
            }
            // Roll contact along the sole as the support foot pitches.
            float ground=base.z+.12f*ankle.y+.093f+.183f*std::sin(.116f-pitch);
            ankle.z=(std::max)(ground,ankle.z);
            V joint=knee(socket,ankle,.447f*stature);
            joint.x+=s*(.014f+fold*.098f);
            if(shock>0){
                V bootContact=ankle+X*(s*.063f)-Y*.039f;
                V kneeContact=joint+X*(s*.076f)-Y*.045f;
                V waist=hip+right*(s*.14f)-front*.098f;
                if(r.hitLow){
                    current(bootContact,kneeContact,0,0,4*s);
                    current(kneeContact,waist,.26f,0,7*s);
                }else{
                    current(waist,kneeContact,.48f,0,7*s);
                    current(kneeContact,bootContact,.24f,0,4*s);
                }
            }
            limb[0]={socket,.092f,joint};
            limb[1]={joint,.065f,ankle};
            float thigh=gv||goose?1.06f:1;
            suit.wrap(joint,socket,X,s,thigh,{
                {-.125f,.001f,.001f,640,12,64},{-.076f,.059f,.062f,630,22,64},
                {.01f,.073f,.079f,603,24,64},{.175f,.074f,.081f,569,23,62},
                {.414f,.09f,.101f,530,28,58},{.65f,.103f,.113f,483,34,51},
                {.868f,.104f,.113f,441,34,47},{1,.09f,.097f,419,34,43},
                {1.125f,.041f,.053f,407,18,42},{1.16f,0,0,405,8,42}});
            suit.wrap(ankle,joint,X,s,thigh,{
                {-.08f,.041f,.047f,823,15,73},{.062f,.052f,.061f,787,15,73},
                {.25f,.054f,.064f,745,17,71},{.505f,.072f,.081f,695,23,68},
                {.666f,.078f,.084f,660,24,66},{.84f,.064f,.065f,631,21,65},
                {1,.069f,.072f,604,22,64},{1.09f,.001f,.001f,592,13,64}});
            if(!m.lite){
                V shank=(joint-ankle).unit();
                V outwards=shank.cross(X).unit();
                V guard=joint+outwards*.064f;
                m.oval(guard,.052f,.021f,.069f,ink,shank);
                m.tube(guard+outwards*.02f-X*.029f,guard+outwards*.02f+X*.029f,.004f,suitGlow(id)*.69f,6);
                V footTop=ankle+shank*.059f;
                m.tube(footTop,footTop+shank*.021f,.062f,ink);
                m.tube(footTop+X*(s*.059f),footTop+X*(s*.065f),.015f,metal,8);
            }
            V toe={0,std::cos(pitch),std::sin(pitch)},sole={0,-toe.z,toe.y};
            V shoe=ankle-sole*.036f;
            limb[2]={shoe-toe*.028f,.06f,shoe+toe*.147f};
            suit.wrap(shoe-sole*.054f,shoe+sole*.105f,X,s,1,{
                {0,.055f,.081f,855,18,76},{.22f,.064f,.088f,847,19,75},
                {.61f,.06f,.077f,824,16,74},{1,.047f,.055f,795,14,72}});
            m.oval(shoe+toe*.091f-sole*.022f,.067f,.119f,.047f,ink,sole);
            m.oval(shoe+toe*.056f-sole*.054f,.069f,.154f,.022f,{.013f,.015f,.021f},sole);
            m.block(shoe-toe*.083f, X*.029f,toe*.006f,sole*.009f,suitGlow(id)*.55f);
        }
        V shoulder=hip+up*(.437f*stature)+right*(s*.195f*build);
        float angle=-.21f-(.95f+effort*.095f)*s*std::sin(cycle-.117f);
        V elbow=shoulder+V{s*.048f,.318f*std::sin(angle),-.318f*std::cos(angle)};
        float flex=angle+.26f+.205f*std::cos(cycle-.23f)*s;
        V wrist=elbow+V{-.044f*s,.272f*std::cos(flex),.272f*std::sin(flex)};
        if(cockpit){
            wrist={lane[0]+.28f*s,.37f-.15f*swing,1.14f-.097f*swing+.134f*air-.16f*low};
            wrist=wrist+V{.047f*s*recoil,.05f*recoil,.11f*recoil+.04f*twitch*s};
            wrist=wrist+V{.115f*s*trip,.074f*trip,-.133f*trip+.10f*s*catchStep};
            elbow=wrist+V{.136f*s,-.33f,-.21f};
        }else{
            V apex=shoulder+V{.065f*s,ahead?-.31f:.269f,ahead?.024f:-.151f};
            elbow=blend(elbow,apex,tuck);
            wrist=blend(wrist,apex+V{-.038f*s,ahead?-.229f:.194f,ahead?-.159f:.214f},tuck);
            V brace=shoulder+V{.066f*s,ahead?.099f:-.303f,ahead?-.307f:-.03f};
            elbow=blend(elbow,brace,fold);
            wrist=blend(wrist,brace+V{.032f*s,ahead?.147f:-.231f,ahead?-.19f:-.163f},fold);
            V lower=blend((wrist-elbow).unit(),captured(bone+3),.66f-.28f*fold).unit();
            elbow=shoulder+blend((elbow-shoulder).unit(),captured(bone+2),.68f-.32f*fold).unit()*.319f;
            if(trip>0){
                float balance=s*sideStep;
                V thrown=V{.77f*s,-.48f*balance,-.44f+.28f*catchStep*s}.unit();
                elbow=shoulder+blend((elbow-shoulder).unit(),thrown,trip).unit()*.319f;
                lower=blend(lower,V{s*.52f,.28f-.55f*balance,-.47f+.39f*balance}.unit(),trip).unit();
            }
            if(recoil>0){
                V upper=V{s*.85f,-.19f,.02f+.18f*s+.26f*twitch}.unit();
                elbow=shoulder+blend((elbow-shoulder).unit(),upper,recoil).unit()*.319f;
                lower=blend(lower,V{s*.37f,.28f,.82f+.29f*twitch}.unit(),recoil).unit();
            }
            wrist=elbow+lower*.276f;
            limb[3]={shoulder,.074f,elbow};
            limb[4]={elbow,.052f,wrist};
            float arm=gv?106.f:dj?85.f:96.f;
            suit.wrap(elbow,shoulder,X,s,build,{
                {-.11f,.001f,.001f,341,11,107},{.03f,.056f,.062f,317,16,106},
                {.384f,.068f,.076f,275,17,arm+4},{.62f,.069f,.076f,249,19,arm},
                {.674f,.078f,.087f,239,20,arm},{.914f,.089f,.096f,203,21,arm},
                {1.128f,.071f,.085f,184,16,arm-8},{1.225f,.005f,.006f,175,3,arm-16}});
            if(id<2&&!m.lite){
                // Overlapping deltoid shells with a recessed luminous vent.
                V cap=shoulder+right*(.018f*s)+up*.006f;
                suit.wrap(cap-up*.076f,cap+up*.091f,right,s,build,{
                    {0,.066f,.065f,241,13,arm+3},{.09f,.087f,.084f,236,17,arm+2},
                    {.26f,.091f,.099f,222,19,arm},{.57f,.094f,.103f,207,18,arm},
                    {.79f,.077f,.083f,194,14,arm-4},{.91f,.056f,.061f,183,11,arm-9},
                    {1,.001f,.001f,178,1,arm-13}},false);
                V outer=cap+right*(s*.094f*build);
                m.tube(outer-front*.027f,outer+front*.027f,.008f,ink,8);
                m.tube(outer+right*(s*.005f)-front*.022f,outer+right*(s*.005f)+front*.022f,.004f,suitGlow(id),6);
            }
            if(dj){
                V armAxis=(shoulder-elbow).unit();
                for(int band=0;band<3;band++){
                    V cuff=elbow+armAxis*(band*.022f+.004f);
                    m.lathe(cuff,cuff+armAxis*.027f,.067f,.068f,band==2?metal*.25f:ink,{{0,.95f},{.4f,1.09f},{1,.94f}},16);
                }
            }
            if(xt){
                V peak=shoulder+up*.104f+right*(s*.034f);
                for(int k=0;k<9;k++){
                    auto edge=[&](int q){return shoulder+right*(.101f*std::sin(q*tau/9))+front*(.102f*std::cos(q*tau/9));};
                    V a=edge(k),b=edge(k+1);
                    for(int row=0;row<5;row++){
                        V c=blend(a,peak,row*.2f),d=blend(b,peak,row*.2f);
                        V e=blend(a,peak,row*.2f+.2f),f=blend(b,peak,row*.2f+.2f);
                        V glint=V{.19f,.46f,.91f}*(.79f+.71f*scatter(k+row*23));
                        m.panel(c,d,f,e,glint);
                        m.tube(c,d,.0028f,ice,5);
                    }
                    m.tube(a,peak,.0017f,k%2?silver:gold,5);
                }

                m.tube(shoulder,shoulder+up*.013f,.102f,gold,8);
            }
        }
        if(shock>0){
            V bend=elbow+X*(s*.044f)-Y*.052f;
            V hand=wrist+X*(s*.036f)-Y*.033f;
            if(!cockpit){
                V deltoid=shoulder+right*(s*.052f)-front*.094f;
                V waist=hip+right*(s*.14f)-front*.098f;
                V back=hip+up*.295f-front*(goose?.225f:.159f)+right*(s*.065f);
                if(r.hitLow){
                    current(waist,back,.48f,0,3*s);
                    current(back,deltoid,.71f,0,9*s);
                }else{
                    current(deltoid,back,1,0,9*s);
                    current(back,waist,.74f,0,3*s);
                }
                // Cross the back between both shoulder electrodes on a secondary path.
                if(s>0&&!m.lite){
                    V opposite=deltoid-right*(.39f*build+.104f);
                    V ridge=neck-up*.106f-front*(goose?.259f:.166f);
                    current(deltoid,ridge,1,.074f,21);
                    current(ridge,opposite,1,.135f,22);
                }
                current(deltoid,bend,1,r.hitLow?.015f:0.f,6*s);
                current(deltoid,neck+up*.112f-front*.093f+right*(s*.079f),1,.018f,2*s);
            }
            current(bend,hand,1,cockpit?0.f:.072f,12*s);
        }
        suit.wrap(wrist,elbow,X,s,build,{
            {-.06f,.04f,.041f,438,12,127},{.09f,.043f,.049f,415,13,127},
            {.36f,.048f,.052f,392,14,123},{.69f,.065f,.067f,361,17,119},
            {.83f,.066f,.068f,343,17,115},{1,.052f,.058f,321,15,109},
            {1.11f,.001f,.001f,311,10,108}});
        V along=(wrist-elbow).unit(),over=along.cross(X).unit();
        V palm=wrist+along*.05f;
        m.oval(palm,.037f,.048f,.069f,ink,along);
        if(!m.lite||cockpit){
            m.oval(palm+X*(s*.028f),.014f,.039f,.046f,metal*.48f,along);
            for(int j=0;j<4;j++){
                V root=palm+over*((j-1.5f)*.0205f)+along*.030f;
                float length=(j==0?.91f:j==1?1.f:j==2?.96f:.79f);
                V tipColor=dj?V{.49f,.216f,.12f}:ink;
                V curl=X*(-s);
                V firstJoint=root+(along*.032f+curl*(.016f*(1-fold)))*length;
                V secondJoint=firstJoint+blend(curl*.025f,along*.024f,fold)*length;
                V end=secondJoint+blend(curl*.009f-along*.017f,along*.018f,fold)*length;
                m.tube(root,firstJoint,.0113f,ink,8);
                m.oval(root,.0116f,.012f,.014f,metal*.29f,along);
                m.oval(firstJoint,.0105f,.0105f,.011f,tipColor);
                m.tube(firstJoint,secondJoint,.0102f,tipColor,7);
                m.oval(secondJoint,.0096f,.0101f,.0105f,tipColor);
                m.tube(secondJoint,end,.0095f,tipColor,7);
                m.oval(end,.0094f,.0097f,.01f,tipColor);
            }
            V thumb=palm-X*(s*.031f)+over*.025f;
            m.oval(thumb,.019f,.02f,.035f,ink,along);
            m.tube(thumb,thumb+along*.039f-over*.019f,.014f,dj?V{.5f,.27f,.12f}:ink,9);
        }
    }
    if(!cockpit&&track!=0){
        V u=radial(track/radius),v=Z.cross(u),root=deck(track,lane[i]);
        auto rotate=[&](V p){return u*p.x+v*p.y+Z*p.z;};
        for(int j=0;j<12;j++){
            body[j].a=root+rotate(body[j].a-X*lane[i]);
            body[j].b=root+rotate(body[j].b-X*lane[i]);
        }
        for(auto q=first;q<m.size();q++){
            auto& vert=m.vertices[q];
            vert.pos=root+rotate(vert.pos-X*lane[i]);
            vert.normal=rotate(vert.normal);
        }
    }
}
} // namespace helix
