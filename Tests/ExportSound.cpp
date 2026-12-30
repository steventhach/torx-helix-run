// Render an offline event list for verifying the bank without replacing any shipped WAVs.
#include "HelixSound.h"
#include <cstdio>
#include <cassert>
int main(){
    using namespace helix;
    Game game;
    SoundStage bus;
    game.begin(517);
    for(int f=0;f<900;++f){
        if(game.phase==Phase::Race&&game.until()<=.23&&game.now-game.run[0].moved>.49&&game.target().number!=3){
            game.action(game.target().needs);game.action(Move::Duck,false);
        }
        game.step(1./60);
        bus.frame(game,1.f/60,game.zoomSpeed());
        game.numCues=0;
        for(int j=0;j<bus.count;j++){
            auto s=bus.shots[j];
            assert(((s.clip>=0&&s.clip<hallLoop)||isArcClip(s.clip)||isShockClip(s.clip))&&s.gain>0&&s.pitch>.5f);
            printf("%d SFX_%02d.wav %.4f %.4f %d\n",f,s.clip,s.gain,s.pitch,s.runner);
        }
    }
}
