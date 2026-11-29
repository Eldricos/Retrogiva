// SPDX-License-Identifier: GPL-3.0-or-later
#include "demo/scene.h"
#include "graphics/retro.h"
#include "graphics/material.h"
#include <cmath>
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
    TextureId grille=0,lightmap=0,reflection=0,emission=0; MeshId panel=0;
    ~Resources(){if(room)r.destroyMesh(room);if(cube)r.destroyMesh(cube);if(panel)r.destroyMesh(panel);
        for(auto t:{grille,lightmap,reflection,emission})if(t)r.destroyTexture(t);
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
        auto panelMesh=demo::cube();
        // Reuse front face only, with a separate UV2 set for the lightmap.
        panelMesh.vertices.resize(4);panelMesh.indices.resize(6);
        for(auto &v:panelMesh.vertices){v.uv2[0]=v.uv[0];v.uv2[1]=v.uv[1];}
        if(auto e=r.createMesh(panelMesh.vertices,panelMesh.indices,panel))return e;
        std::vector<uint8_t> pixels(64*64*4);
        TextureParams p;p.mipmaps=false;p.clamp=true;
        auto make=[&](TextureId &id,int kind){
            for(int y=0;y<64;++y)for(int x=0;x<64;++x){
                auto i=size_t(y*64+x)*4;
                bool bar=x%16<4||y%16<4;
                int glow=std::max(0,230-5*(std::abs(x-32)+std::abs(y-32)));
                int value=kind==0?150:kind==1?80+glow/2:kind==2?glow:((x/8+y/8)%2?0:120);
                pixels[i]=uint8_t(value);pixels[i+1]=uint8_t(kind==3?value/2:value);pixels[i+2]=uint8_t(kind==3?value/8:value);
                pixels[i+3]=uint8_t(kind==0?(bar?255:0):255);
            }
            return r.createTexture(64,64,pixels.data(),p,id);
        };
        if(auto e=make(grille,0))return e;
        if(auto e=make(lightmap,1))return e;
        if(auto e=make(reflection,2))return e;
        if(auto e=make(emission,3))return e;
        return Error::success();
    }
};
struct AudioGuard {System &sys;~AudioGuard(){sys.stopAudio();}};
struct ComputeGuard {~ComputeGuard(){setComputeFactory({});}};
}
int run(int width,int height){
    SdlSystem sys;
    if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva — M2.4 material demonstration");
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
    Camera cam;bool quit=false,fog=true,cull=true,relative=true,showMaterials=true;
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
                    case 'm':showMaterials=!showMaterials;break;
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
        const float seconds=float(now-start)/1000;
        material::Fog sceneFog;
        if(fog)sceneFog={{0.10f,0.12f,0.15f},4,18};
        material::Queue queue;
        material::Material wall;wall.name="steel";wall.base=res.steel[colorMode][sampling];wall.doubleSided=!cull;
        material::Instance room;room.mesh=res.room;room.indexCount=36;
        queue.add(wall,room,seconds,sceneFog);
        material::Material brass=wall;brass.name="brass";brass.base=res.brass[colorMode][sampling];
        if(showMaterials){brass.environment=res.reflection;brass.reflection=.22f;}
        material::Instance cube;cube.mesh=res.cube;cube.indexCount=36;cube.model=cubeModel(seconds);cube.center={0,1.4f,0};
        queue.add(brass,cube,seconds,sceneFog);
        if(showMaterials){
            auto panel=[&](material::Material m,float x,float y,float z){
                material::Instance i;i.mesh=res.panel;i.indexCount=6;i.center={x,y,z+1};
                i.model=identity();i.model[0]=.65f;i.model[5]=.65f;i.model[12]=x;i.model[13]=y;i.model[14]=z;
                m.doubleSided=true;queue.add(m,i,seconds,sceneFog);
            };
            material::Material grille;grille.name="cutout grille";grille.base=res.grille;grille.surface=material::SurfaceMode::cutout;
            panel(grille,-2.5f,1.4f,-2);
            material::Material glass;glass.name="glass";glass.lighting=material::Lighting::unlit;glass.surface=material::SurfaceMode::translucent;glass.tint={.25f,.65f,.8f,.35f};
            panel(glass,2.5f,1.4f,-2);
            material::Material lamp;lamp.name="emissive panel";lamp.base=res.steel[colorMode][sampling];lamp.emissive=res.emission;lamp.uvScroll={.1f,0};
            panel(lamp,-2.5f,2.8f,-2);
            material::Material mapped; mapped.name="lightmapped panel";mapped.base=res.brass[colorMode][sampling];mapped.lightmap=res.lightmap;
            panel(mapped,2.5f,2.8f,-2);
        }
        Vec3 forward{std::sin(cam.yaw)*std::cos(cam.pitch),std::sin(cam.pitch),-std::cos(cam.yaw)*std::cos(cam.pitch)};
        for(const auto &draw:queue.ordered(cam.eye,forward))r->draw(draw);
        std::fill(overlay.pixels.begin(),overlay.pixels.end(),uint8_t(0));
        ++frames;if(now-report>=1000){fps=unsigned(frames*1000ull/(now-report));frames=0;report=now;}
        font::drawText(overlay,8,8,"RETROGIVA M2.4 | "+std::to_string(width)+"x"+std::to_string(height)+" | "+std::to_string(fps)+" FPS",{255,255,255});
        font::drawText(overlay,8,21,std::string(retro::name(static_cast<retro::Sampling>(sampling)))+" | FOG "+(fog?"ON":"OFF")+" | CULL "+(cull?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,34,std::string("O: TEXTURE COLOR ")+(colorMode==0?"RGBA8888":colorMode==1?"RGB565":"RGB565 DITHER"),{255,220,160});
        font::drawText(overlay,8,47,std::string("P: FRAME COLOR ")+(frameMode==0?"RGBA8888":frameMode==1?"RGB565":"RGB565 DITHER"),{255,220,160});
        font::drawText(overlay,8,60,std::string("I: ")+(display.integerScaling?"INTEGER":"FIT")+" | L: "+(display.smooth?"SMOOTH":"PIXEL")+" | V: VSYNC "+(display.vsync?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,73,"U: FULLSCREEN / I: SCALE / L: PRESENT / V: VSYNC",{255,220,160});
        font::drawText(overlay,8,86,std::string("M: MATERIAL PANELS ")+(showMaterials?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,height-28,"WASD MOVE / MOUSE LOOK / F FILTER / G FOG / C CULL",{255,255,255});
        font::drawText(overlay,8,height-15,"R RESET / T TONE / TAB MOUSE / ESC EXIT",{255,255,255});
        r->endFrame(&overlay);
        sys.delayMillis(1);
    }
    sys.setRelativeMouse(false);
    std::cout<<"Retrogiva demo shutdown\n";return 0;
}
}
