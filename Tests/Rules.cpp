#include "HelixCore.h"
#include <cstdio>
#include <cassert>
using namespace helix;
void tick(Game& g,double t){g.step(t);g.numCues=0;}
void crossGate(Game& g,bool play){
    tick(g,g.until()-.232);
    if(play){g.action(g.target().needs);g.action(Move::Duck,false);}
    tick(g,g.until()+.006);
}
int main(){
    Game electric;electric.switchMode(2);electric.begin(517);tick(electric,3);
    int charges=0;
    for(int j=0;j<60;j++){
        Rod next=electric.target();
        if(electric.until()>.68||!next.charged())assert(electric.charge(next)==0);
        electric.step(electric.until()-.46);
        int arcs=0;
        for(int k=0;k<electric.numCues;++k)arcs+=electric.events[k].what==Signal::Arc;
        assert(arcs==int(next.charged())&&(electric.charge(next)>.99f)==next.charged());
        charges+=arcs;electric.numCues=0;
        crossGate(electric,true);assert(electric.run[0].points==j+1);
    }
    assert(charges>=10&&charges<24);
    puts("PASS  Electric glow and cue synchronized across 60 rods");
    Game impact;impact.begin();tick(impact,3);crossGate(impact,false);
    assert(impact.chase.value<.001f);
    Game slow=impact,fast=impact;
    for(int i=0;i<6;i++)tick(slow,1./24);
    for(int i=0;i<36;i++)tick(fast,1./144);
    assert(slow.chase.value>.1&&slow.chase.value<1&&slow.zoomSpeed()<-.2);
    assert(std::abs(slow.chase.value-fast.chase.value)<.002);
    slow.pause();float saved=slow.chase.value;tick(slow,2);assert(saved==slow.chase.value);
    slow.begin();assert(slow.chase.value==0&&slow.chase.velocity==0);
    puts("PASS  Chase easing, frame rate, pause and reset");
    auto &p=impact.run[0];
    assert(p.setback(p.struck)==0&&p.setback(p.struck+.24)>1.2f);
    assert(p.setback(p.struck+1)==Runner::loss);
    double wait=impact.now;impact.pause();tick(impact,2);assert(impact.now==wait);impact.pause();
    crossGate(impact,true);assert(p.hits==1&&p.points==1&&p.setback(impact.now)==Runner::loss);
    for(int j=2;j<=6;++j){
        auto mark=impact.target().mark;
        assert(fabs(Game::travel(impact.now+impact.until())-mark-(j-1)*Runner::loss)<.00001);
        crossGate(impact,false);assert(p.hits==j);
        tick(impact,.26);assert(fabs(p.setback(impact.now)-j*Runner::loss)<.0001);
    }
    impact.begin();assert(p.setback(impact.now)==0);
    puts("PASS  Permanent knockback, six delayed crossings, pause and round reset");
    Game g;
    g.switchMode(2);g.begin();assert(g.mode==Mode::Solo);
    tick(g,3);assert(g.phase==Phase::Race&&g.now==0);
    g.pause();tick(g,10);assert(g.now==0);g.pause();
    for(int i=0;i<6;++i){crossGate(g,false);assert(g.active==1&&g.run[0].hits==i+1);}
    crossGate(g,true);assert(g.run[0].points==1);
    crossGate(g,false);assert(g.phase==Phase::Finish&&g.run[0].hits==7&&g.best[2]==1);
    puts("PASS  Countdown, pause, miss 6/7 and exactly one point per clear");
    g.begin();
    double old=0;
    float oldSpeed=0;
    int types[3]={},runLength=0,triples=0,shortGaps=0,longGaps=0;
    Move last=Move::Run;
    double mark=0;
    for(int i=0;i<15000;++i){
        auto r=g.gates[0];++types[r.kind];
        assert(r.at-old>.485&&fabs(Game::travel(r.at)-r.mark)<1e-6);
        assert(g.speed()>=oldSpeed);
        double gap=r.mark-mark;
        assert(gap>=8.1999&&gap<=14.321);
        shortGaps+=gap<9.55;longGaps+=gap>12.0;
        runLength=r.needs==last?runLength+1:1;
        assert(runLength<=3);
        triples+=runLength==3;
        last=r.needs;mark=r.mark;
        oldSpeed=g.speed();old=r.at;
        crossGate(g,true);
        assert(g.run[0].points==i+1&&g.run[0].hits==0);
    }
    assert(types[1]>500&&types[2]>500&&shortGaps>1500&&longGaps>1000&&triples>100);puts("PASS  15000 consecutive clears, speed curve, collision timing, both special hazards");
    g.begin();tick(g,g.gates[0].at+3-.9);g.action(Move::Jump);tick(g,.91);
    assert(g.run[0].hits==1);
    g.action(Move::Duck);tick(g,Game::crossing(g.gates[2],1)-g.now+.005);
    assert(g.run[0].points==2&&g.run[0].hits==2);g.action(Move::Duck,false);
    puts("PASS  Early takeoff fails, held duck clears two high rods and fails on a low rod");
    g.hangar();g.switchMode(-1);g.begin(329);tick(g,3);
    while(g.active>1&&g.passed<500)crossGate(g,true);
    assert(g.active==1&&g.phase==Phase::Race);
    for(int j=0;j<7;++j)crossGate(g,false);
    assert(g.active==0&&g.phase==Phase::Finish&&g.rank(0)==1);
    puts("PASS  Practice continues with one survivor and ends on last elimination");
    g.hangar();g.switchMode(-1);g.begin(329);tick(g,3);
    while(g.phase!=Phase::Finish&&g.passed<500)crossGate(g,true);
    assert(g.active==1&&g.rank(0)==1&&g.phase==Phase::Finish);
    printf("PASS  Knockout ends on last survivor at %d rods in %.2fs\n",g.passed,g.now);
    g.begin(123);tick(g,3);
    for(int i=0;i<4;i++){g.run[i].hits=6;g.run[i].planned=false;}
    crossGate(g,false);for(int i=0;i<4;i++)assert(g.rank(i)==1);
    assert(g.phase==Phase::Finish&&g.active==0);
    puts("PASS  Simultaneous eliminations share a tied rank");
    for(unsigned seed=1;seed<=200;++seed){
        Game a,b;a.begin(seed);b.begin(seed);
        for(int i=0;i<7200&&a.phase!=Phase::Finish;++i)tick(a,1./24.);
        for(int i=0;i<43200&&b.phase!=Phase::Finish;++i)tick(b,1./144.);
        assert(a.phase==Phase::Finish&&a.passed==b.passed);
        for(int i=0;i<4;++i)assert(a.run[i].points==b.run[i].points&&a.run[i].hits==b.run[i].hits);
    }
    puts("PASS  Identical AI results at 24 and 144 Hz for 200 seeds");
}
