#include "../Desktop/Hud.h"
int main(){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    try{
        Renderer r;r.init(nullptr,1280,720,nullptr,false,true);
        Game g;Hud hud;hud.init(r);hud.show(g);r.save(L"BuildWork/title.png");g.begin();g.step(4.01);r.upload(g);r.flat(g);hud.show(g);r.save(L"BuildWork/frame.png");
        g.step(g.until()-.24);g.action(Move::Jump);g.step(.21);r.upload(g);r.flat(g);hud.show(g);r.save(L"BuildWork/jump.png");
        g.firstPerson=true;g.step(.67);r.upload(g);r.flat(g);r.save(L"BuildWork/eye.png");
    }catch(const std::exception& e){puts(e.what());return 1;}
}
