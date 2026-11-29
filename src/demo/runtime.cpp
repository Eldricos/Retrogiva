// SPDX-License-Identifier: GPL-3.0-or-later
#include "demo/scene.h"
#include "graphics/retro.h"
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
    Renderer3D &r;MeshId room=0,cube=0;TextureId steel[3][retro::samplingCount]{},brass[3][retro::samplingCount]{};
    ~Resources(){if(room)r.destroyMesh(room);if(cube)r.destroyMesh(cube);
        for(auto &row:steel)for(auto t:row)if(t)r.destroyTexture(t);for(auto &row:brass)for(auto t:row)if(t)r.destroyTexture(t);}
    Error init(){
        auto a=demo::room(),b=demo::cube();
        if(auto e=r.createMesh(a.vertices,a.indices,room))return e;
        if(auto e=r.createMesh(b.vertices,b.indices,cube))return e;
        for(int mode=0;mode<3;++mode){
            auto x=texture(false),y=texture(true);
            auto color=static_cast<retro::ColorMode>(mode);
            if(!retro::quantize(x,64,64,color)||!retro::quantize(y,64,64,color))return Error::fail("Invalid demo texture");
            for(int i=0;i<retro::samplingCount;++i){auto p=retro::sampler(static_cast<retro::Sampling>(i));
                if(auto e=r.createTexture(64,64,x.data(),p,steel[mode][i]))return e;
                if(auto e=r.createTexture(64,64,y.data(),p,brass[mode][i]))return e;}
        }
        return Error::success();
    }
};
struct AudioGuard {System &sys;~AudioGuard(){sys.stopAudio();}};
struct ComputeGuard {~ComputeGuard(){setComputeFactory({});}};
}
int run(int width,int height){
    SdlSystem sys;
    if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva — M2.3 texture and presentation demonstration");
    setComputeFactory(makeSdlCompute);ComputeGuard compute;
    Renderer3D *r=nullptr;
    if(auto e=sys.init3D(width,height,r)){std::cerr<<"GPU initialization failed: "<<e.message<<'\n';return 1;}
    if(!r)return 1;
    std::cout<<"GPU: "<<r->deviceName()<<" | "<<width<<"x"<<height<<"\n";
    Resources res{*r};
    if(auto e=res.init()){std::cerr<<"Resource upload failed: "<<e.message<<'\n';return 1;}
    audio::Mixer mixer(sys.audioRate());AudioGuard audioGuard{sys};
    auto audioError=audio::startMixerOutput(sys,mixer);
    if(audioError)std::cerr<<"Audio unavailable: "<<audioError.message<<'\n';
    auto beep=std::make_shared<audio::Sound>(tone());
    int colorMode=0,frameMode=2;
    int sampling=2;
    DisplayOptions display;
    auto applyDisplay=[&]{display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)!=0;sys.setDisplayOptions(display);};
    applyDisplay();
    r->setFrameColorMode(static_cast<FrameColorMode>(frameMode));
    Camera cam;bool quit=false,fog=true,cull=true,relative=true;
    bool w=false,a=false,s=false,d=false;
    sys.setRelativeMouse(true);
    Surface overlay;overlay.create(width,height,PixelFormat::kRGBA32);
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
                    case 'f':sampling=(sampling+1)%retro::samplingCount;break;
                    case 'i':display.integerScaling=!display.integerScaling;applyDisplay();break;
                    case 'l':display.smooth=!display.smooth;applyDisplay();break;
                    case 'v':display.vsync=!display.vsync;applyDisplay();break;
                    case 'u':display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)==0;sys.setDisplayOptions(display);break;
                    case 'p':frameMode=(frameMode+1)%3;r->setFrameColorMode(static_cast<FrameColorMode>(frameMode));break;
                    case 'o':colorMode=(colorMode+1)%3;break;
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
        r->beginFrame(cam.viewProjection(float(width)/height),cam.eye,{24,29,35});
        DrawCall call;call.mesh=res.room;call.indexCount=36;call.texture=res.steel[colorMode][sampling];call.rgbSource=ColorSource::kVertex;
        call.state.cull=cull?Cull::kBack:Cull::kNone;
        if(fog){call.fogNear=4;call.fogFar=18;call.fogColor={0.10f,0.12f,0.15f};}
        r->draw(call);
        call.mesh=res.cube;call.texture=res.brass[colorMode][sampling];call.model=cubeModel(float(now-start)/1000);r->draw(call);
        std::fill(overlay.pixels.begin(),overlay.pixels.end(),uint8_t(0));
        ++frames;if(now-report>=1000){fps=unsigned(frames*1000ull/(now-report));frames=0;report=now;}
        font::drawText(overlay,8,8,"RETROGIVA M2.3 | "+std::to_string(width)+"x"+std::to_string(height)+" | "+std::to_string(fps)+" FPS",{255,255,255});
        font::drawText(overlay,8,21,std::string(retro::name(static_cast<retro::Sampling>(sampling)))+" | FOG "+(fog?"ON":"OFF")+" | CULL "+(cull?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,34,std::string("O: TEXTURE COLOR ")+(colorMode==0?"RGBA8888":colorMode==1?"RGB565":"RGB565 DITHER"),{255,220,160});
        font::drawText(overlay,8,47,std::string("P: FRAME COLOR ")+(frameMode==0?"RGBA8888":frameMode==1?"RGB565":"RGB565 DITHER"),{255,220,160});
        font::drawText(overlay,8,60,std::string("I: ")+(display.integerScaling?"INTEGER":"FIT")+" | L: "+(display.smooth?"SMOOTH":"PIXEL")+" | V: VSYNC "+(display.vsync?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,73,"U: FULLSCREEN / I: SCALE / L: PRESENT / V: VSYNC",{255,220,160});
        font::drawText(overlay,8,height-28,"WASD MOVE / MOUSE LOOK / F FILTER / G FOG / C CULL",{255,255,255});
        font::drawText(overlay,8,height-15,"R RESET / T TONE / TAB MOUSE / ESC EXIT",{255,255,255});
        r->endFrame(&overlay);
        sys.delayMillis(1);
    }
    sys.setRelativeMouse(false);
    std::cout<<"Retrogiva demo shutdown\n";return 0;
}
}
