#pragma once
// Portable rules. Time in seconds, distances in metres. No engine or platform headers.
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace helix {
inline float sat(float a){ return a<0?0:a>1?1:a; }
inline float ease(float a){ a=sat(a); return a*a*(3-2*a); }
inline float mix(float a,float b,float t){return a+(b-a)*t;}
constexpr float tau=6.28318530718f;
constexpr float lane[4]={0.71f,-0.71f,-2.13f,2.13f};
constexpr int rosterSize=5;
inline const char* name(int i){ static const char* n[]={"Seven","GV","Goose-Black","jICE","xtina"};return n[i%rosterSize]; }
constexpr float portraitX[]={834,880,856,823,850};
enum class Phase { Hangar, Countdown, Race, Paused, Finish };
enum class Mode { Knockout, Practice, Solo };
inline const char* modeName(Mode m) {return m==Mode::Knockout?"Knockout":m==Mode::Practice?"Practice":"Solo";}
enum class Move { Run, Jump, Duck };
enum class Signal { Ready, Start, Leap, Slide, WarnLow, WarnHigh, Clear, Hit, Out, End, Vent, Arc, Shock };
struct Cue { Signal what; int runner; };
struct Rod {
    double at=0, mark=0;
    Move needs=Move::Jump;
    int kind=0; // 1 coolant spill, 2 electrical curtain
    int number=0;
    bool extraCharge=false;
    bool charged()const{return kind==2||extraCharge;}
};
struct Runner {
    int suit=0, points=0, hits=0, streak=0, peak=0;
    double moved=-10, released=-10, struck=-10, scored=-10, plan=0, eliminated=-1;
    Move move=Move::Run, intention=Move::Run;
    float priorAir=0, priorLow=0;
    bool holding=false, planned=false;
    bool alive() const { return hits<7; }
    float air(double t)const{
        if(move!=Move::Jump)return 0;
        float u=sat(float((t-moved)/.49));return 4*u*(1-u);
    }
    float low(double t)const{
        if(move!=Move::Duck)return 0;
        return ease(float((t-moved)/.072))*(holding?1.f:1-ease(float((t-(std::max)(released,moved+.394))/.105)));
    }
    static constexpr float loss=1.24f;
    bool crossed=false, electricHit=false, hitLow=false;
    float shock(double time)const{
        float t=float(time-struck);
        return electricHit&&t>=0?1-ease((t-.365f)/.455f):0;
    }
    float stumble(double time)const{
        float t=float(time-struck);
        if(electricHit||t<0||t>=.55f)return 0;
        // Yield early if the next obstacle already calls for an action.
        float release=moved>struck?1-ease(float(time-moved)/.075f):1.f;
        return ease(t/.117f)*(1-ease((t-.21f)/.34f))*release;
    }
    double nextTime=0;
    float setback(double time)const{
        if(hits==0)return 0;
        // Match the rod's retreat without overtaking it during the impulse.
        float t=sat(float((time-struck)/.234));
        return loss*(hits-1+t*(1.14f-.14f*t));
    }
    bool avoids(const Rod& r) const {return r.needs==Move::Jump ? air(r.at)>=.385f : low(r.at)>=.49f;}
    bool act(Move m,double t,bool held=false){
        if(!alive()||m==Move::Run)return false;
        if(t-moved < (move==Move::Jump?.345:.145))return false;
        priorAir=air(t);priorLow=low(t);
        move=m;moved=t;holding=held&&m==Move::Duck;released=t;return true;
    }
    void release(double t){if(holding){holding=false;released=t;}}
};
// Analytic critically damped response. Reversing direction preserves velocity.
struct LensSpring {
    float value=0, velocity=0;
    void follow(float target,float dt,float omega){
        float delta=value-target;
        float drift=(velocity+omega*delta)*dt;
        float decay=std::exp(-omega*dt);
        value=target+(delta+drift)*decay;
        velocity=(velocity-omega*drift)*decay;
        if(std::abs(value-target)<.00005f&&std::abs(velocity)<.0003f){value=target;velocity=0;}
    }
};
struct Game {
    LensSpring chase;
    Phase phase=Phase::Hangar, beforePause=Phase::Race;
    Mode mode=Mode::Knockout;
    Runner run[4];
    int chosen=0, active=4, passed=0, best[3]={}, numCues=0, serial=0;
    Cue events[32]{};
    Rod gates[4]{}, past[2]{};
    bool warned=false, firstPerson=false, sounds=true, rumble=true, music=true, speedEffects=true;
    double now=0, distance=0, clock=0;
    Move previous=Move::Run;
    Move lastRodMove=Move::Run;
    int repeatedMoves=0,nextHazard=0,lastCharged=0;
    unsigned int layout=1, brains=2;
    int count()const{return mode==Mode::Solo?1:4;}
    static float roll(unsigned int& n){n^=n<<13;n^=n>>17;n^=n<<5;return float(n>>8)*(1.f/16777216.f);}
    static double travel(double t){return t>0?16.8*t-10.6*46.*(1.-std::exp(-t/46.)):6.2*t;}
    static float speedAt(double t){return t>0?float(16.8-10.6*std::exp(-t/46.)):6.2f;}
    float speed()const{return speedAt(now);}
    // A short envelope at each whole metre per second. Derive from the same
    // speed curve as the course so pauses and dropped frames do not retrigger it.
    float surge()const{
        if(!speedEffects||phase!=Phase::Race||speed()<7.f)return 0;
        double threshold=std::floor(speed());
        double start=-46.*std::log((16.8-threshold)/10.6);
        float age=float(now-start);
        return ease(age/.092f)*(1-ease((age-.105f)/.64f));
    }
    const Rod& target()const{return gates[run[0].crossed?1:0];}
    float chargeAge(const Rod& r)const{
        return .67f-float((r.mark-distance+run[0].setback(now))/speed());
    }
    float charge(const Rod& r)const{
        if(!r.charged())return 0;
        float age=chargeAge(r);
        return ease(age/.2f)*ease((.81f-age)/.15f);
    }
    double until()const{return run[0].nextTime-now;}
    static double crossing(const Rod& rod,int hits){
        if(!hits)return rod.at;
        double mark=rod.mark+hits*Runner::loss;
        double t=rod.at+(mark-rod.mark)/speedAt(rod.at);
        for(int j=0;j<3;j++)t+=(mark-travel(t))/speedAt(t);
        return t;
    }
    float trailAt(double at)const{
        float d=0;
        for(int i=0;i<count();++i){
            const auto& p=run[i];
            float lag=p.setback(at);
            if(!p.alive())lag*=1-ease(float(at-p.eliminated-.24)/1.55f);
            d=(std::max)(d,lag);
        }
        return d;
    }
    float trail()const{return trailAt(now);}
    void trackPack(double from,double to){
        // Sample the setback ramp, including frames split by a rod crossing.
        while(from<to){
            double stop=(std::min)(from+1./120.,to);
            float target=(std::min)(6*Runner::loss,trailAt(.5*(from+stop)));
            chase.follow(target,float(stop-from),target<chase.value?5.3f:8.6f);
            from=stop;
        }
    }
    float zoomSpeed()const{
        if(phase!=Phase::Race||firstPerson)return 0;
        return std::tanh(-chase.velocity*.34f);
    }
    double stride(int i)const{return distance*.093+now*(1.18+.019*run[i].suit)+i*.217;}
    float originShift(bool vr=false)const{
        if(vr||firstPerson)return run[0].setback(now);
        return chase.value*.65f;
    }
    double viewDistance(bool vr=false)const{return distance-originShift(vr);}
    Game(){resetRunners();}
    void resetRunners(){chase={};for(int i=0;i<4;++i){run[i]=Runner{};run[i].suit=(chosen+i)%rosterSize;} active=count();}
    void select(int n){if(phase==Phase::Hangar){chosen=(chosen+n+rosterSize)%rosterSize;resetRunners();}}
    void switchMode(int delta=1){if(phase==Phase::Hangar){mode=Mode((int(mode)+delta+3)%3);resetRunners();}}
    void message(Signal s,int i=0){if(numCues<32)events[numCues++]={s,i};}
    void hangar(){phase=Phase::Hangar;now=distance=0;passed=numCues=0;resetRunners();}
    void pause(){
        if(phase==Phase::Paused){phase=beforePause;return;}
        if(phase==Phase::Countdown||phase==Phase::Race){beforePause=phase;phase=Phase::Paused;run[0].release(now);}
    }
    Rod makeRod(int index,double base){
        Rod rod;
        rod.number=index;
        const float jitter=roll(layout);
        const float spacing=roll(layout);
        // Leave room for the full setback. Mix tight pairs with longer recovery gaps.
        double gap;
        if(index==1)gap=10.3;
        else if(index<5)gap=8.4+1.12*jitter;
        else if(spacing<.36f)gap=8.2+1.35*jitter;
        else if(spacing<.84f)gap=9.55+2.22*jitter;
        else gap=11.77+2.55*jitter;
        rod.mark=base+gap;
        double crossingTime=rod.mark/16.8;
        for(int j=0;j<6;++j)crossingTime+=(rod.mark-travel(crossingTime))/speedAt(crossingTime);
        rod.at=crossingTime;

        rod.needs=roll(layout)<.5f?Move::Jump:Move::Duck;
        if(index<=4)rod.needs=index==1||index==4?Move::Jump:Move::Duck;
        else if(repeatedMoves==3)rod.needs=lastRodMove==Move::Jump?Move::Duck:Move::Jump;
        repeatedMoves=rod.needs==lastRodMove?repeatedMoves+1:1;
        lastRodMove=rod.needs;

        if(index==nextHazard){
            rod.kind=rod.needs==Move::Jump?1:2;
            nextHazard=index+4+int(roll(layout)*6.f);
        }
        rod.extraCharge=index==3||(index>=6&&!rod.kind&&index-lastCharged>=3&&roll(layout)<.21f);
        if(rod.charged())lastCharged=index;
        return rod;
    }
    void begin(unsigned int seed=0){
        ++serial; layout=seed?seed:0x96542b37u+unsigned(serial)*3019u;
        brains=layout^0x63a28d41u;if(!brains)brains=2;
        phase=Phase::Countdown;resetRunners();passed=numCues=0;
        now=-3.;distance=travel(now);previous=Move::Run;warned=false;
        lastRodMove=Move::Run;repeatedMoves=0;lastCharged=0;
        nextHazard=6+int(roll(layout)*4.f);
        for(int i=0;i<4;++i)gates[i]=makeRod(i+1,i?gates[i-1].mark:0);
        message(Signal::Ready);for(int i=0;i<count();i++)plan(i,gates[0],Move::Run);
    }
    void action(Move m,bool pressed=true){
        if(!pressed){if(m==Move::Duck)run[0].release(now);return;}
        if(phase==Phase::Race&&run[0].act(m,now,true))message(m==Move::Jump?Signal::Leap:Signal::Slide);
    }
    void plan(int i,const Rod& r,Move last){
        Runner& p=run[i];
        p.nextTime=crossing(r,p.hits);
        if(i==0){warned=false;return;}
        float load=sat((speedAt(p.nextTime)-6.2f)/10.6f);
        float noise=(roll(brains)+roll(brains)-1.f)*(.15f+.23f*load);
        float stress=i==1?.082f:i==2?.144f:.108f;
        float error=.029f+stress*load*1.8f+(r.kind?.045f:0.f);
        if(i==3&&r.number>1)error+=last==r.needs?-.027f:.049f;
        if(p.nextTime-p.struck<1.7)error*=.62f;
        p.intention=r.needs;
        if(roll(brains)<error)p.intention=r.needs==Move::Jump?Move::Duck:Move::Jump;
        p.plan=(std::max)(now+.075,p.nextTime-((i==1?.205:i==2?.285:.235)+noise));
        p.planned=true;
    }
    int rank(int i)const{
        int place=1;
        for(int j=0;j<count();++j)if(j!=i){
            const Runner &a=run[j],&b=run[i];
            if(a.alive()!=b.alive()){if(a.alive())++place;}
            else if(a.points>b.points||(a.points==b.points&&a.hits<b.hits))++place;
        }
        return place;
    }
    void judge(){
        // At most one outstanding rod: six setbacks (7.44 m) fit inside the minimum 8.2 m gap.
        Rod rod=gates[0];rod.at=now;
        bool pending=false;
        for(int i=0;i<count();++i){
            Runner& p=run[i];if(!p.alive()||p.crossed)continue;
            if(p.nextTime>now){pending=true;continue;}
            p.crossed=true;
            if(p.avoids(rod)){
                ++p.points;++p.streak;p.peak=(std::max)(p.peak,p.streak);p.scored=now;
                if(!i)message(Signal::Clear);
            }else{
                p.streak=0;p.struck=now;++p.hits;
                p.electricHit=rod.charged();p.hitLow=rod.needs==Move::Jump;
                message(p.electricHit?Signal::Shock:Signal::Hit,i);
                if(!p.alive()){p.eliminated=now;--active;message(Signal::Out,i);}
            }
            if(p.alive())plan(i,gates[1],rod.needs);
        }
        if(pending)return;
        past[1]=past[0];past[0]=gates[0];++passed;
        for(auto& p:run)p.crossed=false;
        best[int(mode)]=(std::max)(best[int(mode)],run[0].points);
        if(active==0||(active==1&&mode==Mode::Knockout)){phase=Phase::Finish;message(Signal::End);return;}
        for(int k=0;k<3;k++)gates[k]=gates[k+1];
        gates[3]=makeRod(gates[2].number+1,gates[2].mark);
        
    }
    void step(double dt){
        if(!(dt>0)||phase==Phase::Paused)return;
        clock+=dt;
        if(phase==Phase::Hangar||phase==Phase::Finish)return;
        const double end=now+dt;
        if(phase==Phase::Countdown){
            for(int i=-2;i<0;i++)if(now<i&&end>=i)message(Signal::Ready);
            if(end<0){now=end;distance=travel(now);return;}
            phase=Phase::Race;message(Signal::Start);now=0;
        }
        // Resolve events at the crossing, even on a dropped frame.
        while(phase==Phase::Race&&now<end){
            double next=gates[1].at;
            for(int i=0;i<count();i++)if(run[i].alive()&&!run[i].crossed)next=(std::min)(next,run[i].nextTime);
            const Rod& r=target();
            double stop=(std::min)(end,next);
            trackPack(now,stop);
            now=stop;distance=travel(now);
            if(run[0].alive()&&!warned&&until()<=.48){
                warned=true;
                message(r.kind==1?Signal::Vent:r.needs==Move::Jump?Signal::WarnLow:Signal::WarnHigh);
                if(r.charged())message(Signal::Arc);
            }
            for(int i=1;i<count();++i){
                Runner& p=run[i];if(p.planned&&p.plan<=now){
                    p.planned=false;p.act(p.intention,p.plan);
                }
            }
            if(now>=next)judge();
        }
    }
};
} // namespace helix
