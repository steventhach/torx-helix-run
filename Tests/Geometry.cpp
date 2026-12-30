#include "HelixScene.h"
#include "HelixSound.h"
#include <cstdio>
#include <cassert>
using namespace helix;
void inspect(Geo& mesh){
    for(uint32_t idx:mesh.indices)assert(idx<mesh.size());
    for(Vert v:mesh.vertices)assert(std::isfinite(v.pos.length()+v.rgb.length()+v.normal.length()));
    assert(mesh.indices.size()%3==0);
}
int main(){
    // Isolate the electrical leader from running movement.
    Geo young,full,repeat,late;
    auto arcSample=[](Geo& dst,float t){discharge(dst,X,Y,t,.18f,1.f,82u,.012f,.072f,20);inspect(dst);};
    arcSample(young,.04f);arcSample(full,.19f);arcSample(repeat,.19f);arcSample(late,.33f);
    assert(young.size()>0&&young.size()<full.size()&&repeat.size()==full.size());
    for(unsigned j=0;j<repeat.size();j++)assert((repeat.vertices[j].pos-full.vertices[j].pos).length()==0);
    assert((late.vertices[12].pos-full.vertices[12].pos).length()>.00001f);
    puts("PASS  Leader growth, time-varying path and identical paused discharge");
    Game particles;particles.begin(517);particles.step(3.7);
    Geo cloud,frozen,nextCloud,lowCost;
    mapParticles(cloud,particles,false);inspect(cloud);assert(cloud.size()>400);
    particles.pause();particles.step(.5);mapParticles(frozen,particles,false);
    assert(cloud.size()==frozen.size());
    for(unsigned k=0;k<cloud.size();k++)assert((cloud.vertices[k].pos-frozen.vertices[k].pos).length()==0);
    particles.pause();particles.step(.0625);mapParticles(nextCloud,particles,false);
    assert(cloud.size()!=nextCloud.size()||(cloud.vertices[0].pos-nextCloud.vertices[0].pos).length()>.0001f);
    lowCost.lite=true;mapParticles(lowCost,particles,true);inspect(lowCost);
    assert(lowCost.size()>0&&lowCost.size()<nextCloud.size());
    puts("PASS  Three.quarks particle playback, pause, changing position and lighter visor");
    SparkDeck deckPlane(deck(0,0,.7f));
    V contact=deckPlane.origin;
    V velocity={.1f,2.2f,-3.5f};
    V hop=emberRebound(deckPlane,contact,velocity,.08f);
    V second=emberRebound(deckPlane,contact,velocity,.23f);
    V rested=emberRebound(deckPlane,contact,velocity,.47f);
    assert(hop.z>deckPlane.height(hop)+.03f&&hop.y>contact.y);
    assert(second.z>deckPlane.height(second)&&second.z-deckPlane.height(second)<hop.z-deckPlane.height(hop));
    assert(std::abs(rested.z-deckPlane.height(rested))<.00001f&&rested.y>hop.y);
    Geo flash;
    for(int i=0;i<10;i++)addDeckFlash(flash,contact,float(i+1)/10);
    assert(flash.deckFlashCount==deckFlashLimit);
    for(auto value:flash.deckFlashes)assert(value.energy>=.5f);
    flash.clear();assert(flash.deckFlashCount==0);
    puts("PASS  Ember bounces lose energy and only the strongest floor flashes are retained");
    Game g;
    for(int id=0;id<rosterSize;++id){
        Geo rig;
        g.hangar(); g.select(id-g.chosen); g.begin();g.step(3);
        for(int f=0;f<144;++f){
            if(f==24)g.action(Move::Jump);
            if(f==69)g.action(Move::Duck);
            if(f==88)g.action(Move::Duck,false);
            g.step(1./120); rig.clear(); runner(rig,g,0);
            inspect(rig);
            for(int bone=0;bone<12;bone++){
                auto c=rig.shadows.shape[bone];
                assert(c.width>0&&std::isfinite(c.a.length()+c.b.length())&&(c.b-c.a).length()>.001f);
            }
            unsigned textured=0;
            for(const auto& v:rig.vertices)if(v.rgb.z < -5.5f){
                assert(v.rgb.z==-6.f-id||v.rgb.z==-11.f-id);
                assert(v.rgb.x>=0&&v.rgb.x<=1&&v.rgb.y>=0&&v.rgb.y<=1);
                textured++;
            }
            assert(textured>1500);
            for(size_t i=0;i<rig.indices.size();i+=3){
                bool useSuit=rig.vertices[rig.indices[i]].rgb.z < -5.5f;
                for(size_t k=1;k<3;++k)assert((rig.vertices[rig.indices[i+k]].rgb.z < -5.5f)==useSuit);
            }
        }
    }
    for(int id=0;id<rosterSize;id++){
        g.hangar();g.select(id-g.chosen);g.begin();g.step(3);
        Geo sim;
        for(int frame=0;frame<130;++frame){
            if(frame==15)g.action(Move::Jump);
            if(frame==58)g.action(Move::Duck);
            if(frame==87)g.action(Move::Duck,false);
            g.step(1./60);sim.clear();runner(sim,g,0);
            for(auto& row:sim.drape[0].weave)for(auto& sw:row)assert(std::abs(sw.displacement)<.022f);
            if(id==2)for(auto& row:sim.drape[0].panel)for(auto& p:row)assert(p.p.length()<4);
            if(id==3)for(auto& p:sim.drape[0].lock)assert(p.p.length()<4);
        }
        auto saved=sim.vertices;
        sim.clear();runner(sim,g,0);
        assert(sim.size()==saved.size());
        for(size_t k=0;k<saved.size();k++)assert((sim.vertices[k].pos-saved[k].pos).length()<.00001f);
    }
    puts("PASS  Fabric stability and identical repeated poses on pause");
    puts("PASS  Five suit atlases, UV ranges and Unreal material boundaries across 720 poses");
    Geo geo;
    for(int lite=0;lite<2;lite++){
        geo.lite=bool(lite);geo.clear();buildHall(geo);inspect(geo);
        printf("Hall tier %d: %u vertices, %zu triangles\n",lite,geo.size(),geo.indices.size()/3);
        unsigned peak=0;
        for(int j=0;j<5;j++){
            g.hangar();g.select(1);g.begin();g.step(3);
            for(int i=0;i<300;++i){if(i%18==0)g.action(i%36?Move::Jump:Move::Duck);if(i%18==8)g.action(Move::Duck,false);
                g.step(1./20);dynamicScene(geo,g,lite==1);inspect(geo);peak=(std::max)(peak,geo.size());}
        }
        printf("PASS  1500 frames, peak %u dynamic vertices, valid normals and indices\n",peak);
    }
    for(int id=0;id<rosterSize;id++){
        Game match;match.switchMode(2);match.select(id);match.begin(517);match.step(3);
        SoundStage bus;
        for(int n=1;n<=4;n++){
            match.numCues=0;
            match.step(match.until()+.001);
            bus.frame(match,.016f,0);
            int zaps=0,hits=0;
            for(int k=0;k<bus.count;k++){
                int c=bus.shots[k].clip;
                zaps+=isShockClip(c);hits+=c==int(Signal::Hit)||c==hitAlt;
            }
            assert(zaps==(n==3)&&hits==(n!=3));
            assert(match.run[0].electricHit==(n==3));
            if(n!=3){
                auto& r=match.run[0];assert(r.stumble(match.now+.17)>.95f&&r.stumble(match.now+.6)==0);
                continue;
            }
            assert(match.run[0].stumble(match.now+.18)==0);
            match.step(.13);assert(match.run[0].shock(match.now)>.99f);
            match.pause();match.step(.5);assert(match.run[0].shock(match.now)>.99f);match.pause();
            for(bool fp:{false,true}){
                Geo charged,plain;
                runner(charged,match,0,fp);
                match.run[0].electricHit=false;runner(plain,match,0,fp);match.run[0].electricHit=true;
                inspect(charged);assert(charged.size()>plain.size());
            }
            match.step(.36);assert(match.run[0].shock(match.now)>.7f);
            match.step(.35);assert(match.run[0].shock(match.now)==0);
            assert(std::abs(match.run[0].setback(match.now)-3*Runner::loss)<.001);
        }
    }
    Game sprint;sprint.switchMode(2);sprint.begin(517);sprint.step(3.-46.*std::log(9.8/10.6)+.125);
    assert(sprint.surge()>.97f);auto vrEye=camera(sprint,true).eye, movingEye=camera(sprint).eye;
    sprint.speedEffects=false;assert(sprint.surge()==0&&(camera(sprint,true).eye-vrEye).length()==0);
    assert((movingEye-camera(sprint).eye).length()>.001f);
    SoundStage audio;sprint.numCues=0;audio.frame(sprint,.4f,0);assert(audio.song>.67f);
    sprint.music=false;audio.frame(sprint,1.f,0);assert(audio.song<.001f);
    sprint.music=true;
    while(sprint.phase==Phase::Race){
        sprint.numCues=0;sprint.step(sprint.until()+.001);
    }
    audio.frame(sprint,.02f,0);int crashes=0;
    for(int k=0;k<audio.count;k++)if(audio.shots[k].clip==int(Signal::Out)){
        ++crashes;assert(audio.shots[k].gain>.75f);
    }
    assert(crashes==1);
    puts("PASS  Stumble, extended arcs, acceleration FX, VR isolation, music toggle and KO crash");
    Game pack;pack.begin(517);pack.step(3);
    // Keep all four runners aligned for a simultaneous miss by the three rivals.
    for(int j=0;j<2;j++){
        for(auto& r:pack.run)r.planned=false;
        pack.step(pack.until()-.22);
        for(auto& r:pack.run)assert(r.act(pack.target().needs,pack.now));
        pack.step(pack.until()+.01);
        for(auto& r:pack.run)assert(r.hits==0);
    }
    pack.numCues=0;
    for(int i=1;i<4;i++){pack.run[i].planned=false;pack.run[i].move=Move::Run;}
    pack.step(pack.until()-.22);pack.action(Move::Duck);pack.step(pack.until()+.09);
    assert(!pack.run[0].electricHit&&pack.run[0].points==3);
    for(int i=1;i<4;i++)assert(pack.run[i].shock(pack.now)>0);
    puts("PASS  Charged vs ordinary hit, single zap, clear, pause, shock geometry, rivals and permanent loss");
    SoundStage stage;g.hangar();g.switchMode(2);g.begin();
    int steps=0,landed=0;
    for(int f=0;f<300;f++){
        if(f==212)g.action(Move::Jump);
        g.step(1./60);stage.frame(g,1.f/60,g.zoomSpeed());g.numCues=0;
        for(int j=0;j<stage.count;j++){
            int k=stage.shots[j].clip;assert((k>=0&&k<hallLoop)||isArcClip(k)||isShockClip(k));
            if(k>=boots&&k<landing){assert(g.run[0].air(g.now)<.02);steps++;}
            if(k==landing||k==landing+1)landed++;
        }
    }
    assert(steps>8&&landed==1);
    Game mix;mix.begin(517);mix.step(4);
    mix.numCues=0;
    mix.message(Signal::WarnLow);
    mix.message(Signal::Clear);
    stage.frame(mix,.3f,0);
    int clears=0,warnings=0;
    for(int k=0;k<stage.count;++k){
        const auto& shot=stage.shots[k];
        assert(shot.runner==0&&shot.gain<.3f);
        clears+=shot.clip==int(Signal::Clear);
        warnings+=shot.clip==int(Signal::WarnLow);
    }
    assert(clears==1&&warnings==1&&stage.song>.61f);

    g.pause();stage.frame(g,.1f,0);assert(!stage.count);
    puts("PASS  Synchronized steps, landing, silence on pause");
}
