#pragma once
#include "HelixMesh.h"
namespace helix {
constexpr int rate=48000;
// Clips 0–11 correspond to the original gameplay signals. Keep SourceArt, RC and the UE importer aligned.
constexpr int boots=12, landing=20, leapAlt=22, slideAlt=23, hitAlt=24, rush=25,
              lensIn=27, lensOut=28, zap=29, hallLoop=30, airLoop=31, musicLoop=32, arcAlt=33, shockAlt=35, clipCount=37;
inline bool isArcClip(int clip){return clip==int(Signal::Arc)||(clip>=arcAlt&&clip<shockAlt);}
inline bool isShockClip(int clip){return clip==zap||(clip>=shockAlt&&clip<clipCount);}
struct Shot {
    int clip=0, runner=0;
    float gain=0, pitch=1;
    bool centered=false;
};
inline V origin(Shot s,const Game& g,bool vr=false){
    bool ahead=s.clip==int(Signal::Vent)||isArcClip(s.clip);
    float at=g.originShift(vr)-g.run[s.runner].setback(g.now);
    if(ahead)at+=float((std::max)(.1,g.target().mark+g.run[0].setback(g.now)-g.distance));
    return deck(at,lane[s.runner],s.clip>=boots&&s.clip<leapAlt?.09f:ahead&&g.target().needs==Move::Jump?.28f:1.19f);
}
inline float vibration(Cue cue){
    if(cue.runner)return 0;
    return cue.what==Signal::Shock?1.f:cue.what==Signal::Hit?.94f:cue.what==Signal::Out?.82f:cue.what==Signal::Clear?.13f:
        cue.what==Signal::Leap||cue.what==Signal::Slide?.19f:cue.what==Signal::Start?.39f:0;
}
// This director runs on the simulation thread in both builds. Its random stream never touches AI or track generation.
struct SoundStage {
    struct Gait {int plant=0;double lastContact=-10;bool jumping=false;};
    Gait gait{};
    Shot shots[48]{};
    int count=0, serial=-1, lensDirection=0;
    unsigned int noise=498657;
    float hall=0, air=0, song=0, ko=0, rateAir=1, safety=0, dip=0;
    bool racing=false;
    int previousArc=-1,previousShock=-1;
    int variation(int& last){
        int offset=1+int(Game::roll(noise)*2.f);
        last=(last+offset)%3;
        return last;
    }
    float humanize(float size){return 1+(Game::roll(noise)*2-1)*size;}
    void emit(int clip,int who,float gain,float pitch=1,bool center=false){
        if(count<48)shots[count++]={clip,who,gain,pitch,center};
    }
    void frame(const Game& g,float dt,float zoom){
        count=0;
        bool live=g.phase==Phase::Countdown||g.phase==Phase::Race;
        bool reset=g.serial!=serial;
        if(reset||g.phase==Phase::Hangar){
            serial=g.serial;dip=safety=ko=0;
            if(reset){lensDirection=0;previousArc=previousShock=-1;}
            gait={};
        }
        const float speed=sat((g.speed()-6.2f)/10.6f);
        float focus=0;
        if(live&&g.run[0].alive()){
            // Ease down secondary detail just before the warning, release before the crossing.
            float until=float(g.until());
            focus=ease((.575f-until)/.095f)*ease((until-.085f)/.18f);
        }
        safety=mix(safety,focus,1-std::exp(-dt*(focus>safety?42:13)));
        dip*=std::exp(-dt*5.8f);
        ko*=std::exp(-dt*2.8f);
        int outs=0;
        for(int i=0;i<g.numCues;i++)if(g.events[i].what==Signal::Out)++outs;
        bool muted=!g.sounds||g.phase==Phase::Paused;
        for(int i=0;i<g.numCues&&!muted;++i){
            Cue e=g.events[i];int id=int(e.what),who=e.runner;
            int alt=Game::roll(noise)>.5f;
            switch(e.what){
                case Signal::Ready:emit(id,0,.14f,1,true);break;
                case Signal::Start:emit(id,0,.26f,1,true);break;
                case Signal::WarnLow:case Signal::WarnHigh:emit(id,0,.245f,1,true);break;
                case Signal::Vent:emit(id,0,.26f,1,true);break;
                case Signal::Arc:{
                    int cue=variation(previousArc);
                    emit(cue==0?id:arcAlt+cue-1,0,.18f,humanize(.046f));
                    break;
                }
                case Signal::Clear:
                    emit(id,0,.13f,humanize(.062f));break;
                case Signal::Leap:case Signal::Slide:
                    emit(alt?(e.what==Signal::Leap?leapAlt:slideAlt):id,0,e.what==Signal::Leap?.15f:.18f,humanize(.047f));break;
                case Signal::Shock:{
                    if(!who)dip=1;
                    int cue=variation(previousShock);
                    emit(cue==0?zap:shockAlt+cue-1,who,!g.run[who].alive()?.073f:who?.13f*(1-.55f*safety):.36f,humanize(.054f));
                    break;
                }
                case Signal::Hit:
                    if(!who)dip=1;
                    if(g.run[who].alive())emit(alt?hitAlt:id,who,who?.06f*(1-.57f*safety):.35f,humanize(.076f));break;
                case Signal::Out:
                    ko=1;
                    emit(id,who,(who?(g.phase==Phase::Finish?.62f:.34f):.79f)/std::sqrt(float(outs)),humanize(.044f),!who);
                    break;
                case Signal::End:if(!outs)emit(id,0,.18f,1,true);break;
            }
        }
        if(std::abs(zoom)<.075f)lensDirection=0;
        int direction=zoom>0?1:-1;
        if(std::abs(zoom)>.29f&&direction!=lensDirection){
            if(!muted)emit(direction>0?lensIn:lensOut,0,.025f*(1-.42f*safety),humanize(.04f),true);
            lensDirection=direction;
        }
        const float space=(1-.49f*safety)*(1-.55f*dip);
        if(live){
            auto& state=gait;
            const auto& runner=g.run[0];
            bool flight=runner.air(g.now)>.015f;
            int plant=int(std::floor((g.stride(0)-.4)*2));
            bool foot=plant!=state.plant&&!reset;
            bool land=state.jumping&&!flight;
            state.plant=plant;
            state.jumping=flight;
            bool audible=runner.alive()&&!flight&&runner.low(g.now)<=.11f&&g.now-runner.struck>=.265&&!muted;
            bool contact=foot&&g.now-state.lastContact>=.119;
            if(audible&&(land||contact)){
                state.lastContact=g.now;
                constexpr float suitPitch[]={1,.90f,.94f,1.08f,1.035f};
                float pitch=suitPitch[runner.suit]*(1+.069f*speed)*humanize(.044f);
                float gain=space*humanize(.083f);
                if(land)emit(landing+(plant&1),0,.16f*gain,pitch);
                else emit(boots+((plant+8)&7),0,(.093f+.025f*speed)*gain,pitch);
            }
        }
        racing=live;
        float slew=1-std::exp(-dt*(muted?45.f:live?14.f:6.f));
        hall=mix(hall,muted?0.f:(live?.085f:.056f)*space,slew);
        air=mix(air,muted||!live?0.f:(.027f+.053f*speed)*space,slew);
        const float musicLevel=(.76f+.045f*speed)*(1-.092f*safety)*(1-.11f*dip)*(1-.28f*ko);
        song=mix(song,muted||!live||!g.music?0.f:musicLevel,1-std::exp(-dt*(muted||ko>.7f?36.f:8.f)));
        rateAir=.81f+.43f*speed;
    }
};
} // namespace helix
