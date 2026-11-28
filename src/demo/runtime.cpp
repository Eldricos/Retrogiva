// SPDX-License-Identifier: GPL-3.0-or-later
#include "demo/scene.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "backends/graphics/sdl3/sdl_compute.h"
#include "graphics/gpu_compute.h"
#include "graphics/font.h"
#include "audio/mixer.h"
#include <algorithm>
#include <iostream>
#include <string>
namespace retrogiva::demo {
using namespace reluva;
using namespace reluva::gfx;
namespace {
struct Resources {
    Renderer3D &r;MeshId room=0,cube=0;TextureId steel[2]{},brass[2]{};
    ~Resources(){if(room)r.destroyMesh(room);if(cube)r.destroyMesh(cube);
        for(auto t:steel)if(t)r.destroyTexture(t);for(auto t:brass)if(t)r.destroyTexture(t);}
    Error init(){
        auto a=demo::room(),b=demo::cube();
        if(auto e=r.createMesh(a.vertices,a.indices,room))return e;
        if(auto e=r.createMesh(b.vertices,b.indices,cube))return e;
        auto x=texture(false),y=texture(true);
        for(int i=0;i<2;++i){TextureParams p;p.nearest=i!=0;p.mipmaps=true;p.mipNearest=true;
            if(auto e=r.createTexture(64,64,x.data(),p,steel[i]))return e;
            if(auto e=r.createTexture(64,64,y.data(),p,brass[i]))return e;}
        return Error::success();
    }
};
struct AudioGuard {System &sys;~AudioGuard(){sys.stopAudio();}};
struct ComputeGuard {~ComputeGuard(){setComputeFactory({});}};
}
int run(){
    SdlSystem sys;
    if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva — M1.6 GPU demonstration");
    setComputeFactory(makeSdlCompute);ComputeGuard compute;
    Renderer3D *r=nullptr;
    if(auto e=sys.init3D(640,480,r)){std::cerr<<"GPU initialization failed: "<<e.message<<'\n';return 1;}
    if(!r)return 1;
    std::cout<<"GPU: "<<r->deviceName()<<" | 640x480\n";
    Resources res{*r};
    if(auto e=res.init()){std::cerr<<"Resource upload failed: "<<e.message<<'\n';return 1;}
    audio::Mixer mixer(sys.audioRate());AudioGuard audioGuard{sys};
    auto audioError=audio::startMixerOutput(sys,mixer);
    if(audioError)std::cerr<<"Audio unavailable: "<<audioError.message<<'\n';
    auto beep=std::make_shared<audio::Sound>(tone());
    Camera cam;bool quit=false,nearest=false,fog=true,cull=true,relative=true;
    bool w=false,a=false,s=false,d=false;
    sys.setRelativeMouse(true);
    Surface overlay;overlay.create(640,480,PixelFormat::kRGBA32);
    const auto start=sys.getMillis();auto last=start,report=start;unsigned frames=0,fps=0;
    while(!quit){
        Event e;
        while(sys.pollEvent(e)){
            if(e.type==EventType::kQuit||e.type==EventType::kReturnToLauncher)quit=true;
            if(e.type==EventType::kFocusLost){w=a=s=d=false;}
            if(e.type==EventType::kMouseMove&&relative)cam.turn(e.moveX*0.0025f,-e.moveY*0.0025f);
            if(e.type==EventType::kKeyDown||e.type==EventType::kKeyUp){
                bool down=e.type==EventType::kKeyDown;
                switch(e.key){case 'w':w=down;break;case 'a':a=down;break;case 's':s=down;break;case 'd':d=down;break;default:break;}
                if(down&&!e.repeat)switch(e.key){
                    case key::kEscape:quit=true;break;
                    case 'f':nearest=!nearest;break;
                    case 'g':fog=!fog;break;
                    case 'c':cull=!cull;break;
                    case 'r':cam=Camera{};break;
                    case 't':if(!audioError)mixer.play(beep,audio::SoundType::kEffects);break;
                    case key::kTab:relative=!relative;sys.setRelativeMouse(relative);break;
                    default:break;
                }
            }
        }
        if(quit||sys.quitRequested())break;
        const auto now=sys.getMillis();cam.move(float(w)-float(s),float(d)-float(a),float(now-last)/1000);last=now;
        r->beginFrame(cam.viewProjection(640.f/480),cam.eye,{24,29,35});
        DrawCall call;call.mesh=res.room;call.indexCount=36;call.texture=res.steel[nearest];call.rgbSource=ColorSource::kVertex;
        call.state.cull=cull?Cull::kBack:Cull::kNone;
        if(fog){call.fogNear=4;call.fogFar=18;call.fogColor={0.10f,0.12f,0.15f};}
        r->draw(call);
        call.mesh=res.cube;call.texture=res.brass[nearest];call.model=cubeModel(float(now-start)/1000);r->draw(call);
        std::fill(overlay.pixels.begin(),overlay.pixels.end(),uint8_t(0));
        ++frames;if(now-report>=1000){fps=unsigned(frames*1000ull/(now-report));frames=0;report=now;}
        font::drawText(overlay,8,8,"RETROGIVA M1.6 | 640x480 | "+std::to_string(fps)+" FPS",{255,255,255});
        font::drawText(overlay,8,21,std::string(nearest?"NEAREST":"BILINEAR")+" | FOG "+(fog?"ON":"OFF")+" | CULL "+(cull?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,452,"WASD MOVE / MOUSE LOOK / F FILTER / G FOG / C CULL",{255,255,255});
        font::drawText(overlay,8,465,"R RESET / T TONE / TAB MOUSE / ESC EXIT",{255,255,255});
        r->endFrame(&overlay);
        sys.delayMillis(1);
    }
    sys.setRelativeMouse(false);
    std::cout<<"Retrogiva demo shutdown\n";return 0;
}
}
