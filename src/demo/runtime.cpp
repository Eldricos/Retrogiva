// SPDX-License-Identifier: GPL-3.0-or-later
#include "demo/scene.h"
#include "graphics/retro.h"
#include "graphics/render_config.h"
#include <filesystem>
#include "graphics/material.h"
#include <cmath>
#include "backends/platform/sdl3/sdl_system.h"
#include "backends/graphics/sdl3/sdl_compute.h"
#include "graphics/gpu_compute.h"
#include "graphics/font.h"
#include "audio/mixer.h"
#include <algorithm>
#include <atomic>
#include <iomanip>
#include <iostream>
#include <string>
namespace retrogiva::demo {
using namespace reluva;
using namespace reluva::gfx;
namespace {
struct Resources {
    Renderer3D &r;MeshId room=0,cube=0;TextureId steel[3][retro::samplingCount]{},brass[3][retro::samplingCount]{};
    TextureId grille=0,lightmap=0,reflection=0,emission=0; MeshId panel=0, diagnostic=0;
    TextureId ramp[3][retro::samplingCount]{},checker[retro::samplingCount]{};
    ~Resources(){if(room)r.destroyMesh(room);if(cube)r.destroyMesh(cube);if(panel)r.destroyMesh(panel);if(diagnostic)r.destroyMesh(diagnostic);
        for(auto &row:ramp)for(auto t:row)if(t)r.destroyTexture(t);for(auto t:checker)if(t)r.destroyTexture(t);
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
        auto diagnosticData=diagnosticMesh();
        if(auto e=r.createMesh(diagnosticData.vertices,diagnosticData.indices,diagnostic))return e;
        auto checks=diagnosticTexture(true);
        for(int i=0;i<retro::samplingCount;++i){
            auto p=retro::sampler(static_cast<retro::Sampling>(i));
            if(auto e=r.createTexture(256,256,checks.data(),p,checker[i]))return e;
            for(int mode=0;mode<3;++mode){
                auto pixels=diagnosticTexture(false);
                if(!retro::quantize(pixels,256,256,static_cast<retro::ColorMode>(mode)))return Error::fail("Invalid diagnostic texture");
                if(auto e=r.createTexture(256,256,pixels.data(),p,ramp[mode][i]))return e;
            }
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
    Config ini;auto err=ini.load("retrogiva.ini");if(err)std::cerr<<err.message<<'\n';
    auto config=retro::readConfig(ini);
    if(!width){width=config.width;height=config.height;}
    else{config.width=width;config.height=height;}
    SdlSystem sys;
    if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva — M2.6 rendering validation");
    setComputeFactory(makeSdlCompute);ComputeGuard compute;
    Renderer3D *r=nullptr;
    if(auto e=sys.init3D(width,height,r)){std::cerr<<"GPU initialization failed: "<<e.message<<'\n';return 1;}
    if(!r)return 1;
    std::cout<<"GPU: "<<r->deviceName()<<" | "<<width<<"x"<<height<<"\n";
    Resources res{*r};
    if(auto e=res.init()){std::cerr<<"Resource upload failed: "<<e.message<<'\n';return 1;}
    audio::Mixer mixer(sys.audioRate());
    std::atomic<uint64_t> audioFrames{0},audibleFrames{0};
    std::atomic<int> audioPeak{0};
    AudioGuard audioGuard{sys};
    auto audioError=sys.startAudio([&](int16_t *out,int frames){
        mixer.mix(out,frames);
        uint64_t audible=0;int peak=0;
        for(int i=0;i<frames;++i){
            int p=std::max(std::abs(int(out[i*2])),std::abs(int(out[i*2+1])));
            peak=std::max(peak,p);if(p)++audible;
        }
        audioFrames.fetch_add(uint64_t(frames),std::memory_order_relaxed);
        audibleFrames.fetch_add(audible,std::memory_order_relaxed);
        if(peak){int old=audioPeak.load(std::memory_order_relaxed);
            while(old<peak&&!audioPeak.compare_exchange_weak(old,peak,std::memory_order_relaxed)){}}
    });
    if(audioError)std::cerr<<"Audio unavailable: "<<audioError.message<<'\n';
    else std::cout<<"Audio initialized: "<<sys.audioRate()<<" Hz stereo mixer\n";
    auto beep=std::make_shared<audio::Sound>(tone());
    audio::SoundHandle toneHandle=0;uint64_t toneStart=0,toneFrames=0,toneAudible=0;bool tonePending=false,diagnostics=false;
    int colorMode=int(config.texture),frameMode=int(config.frame);
    int sampling=int(config.sampling);
    DisplayOptions display=config.display;
    int confirmedVsync=0;
    bool vsyncKnown=false;
    auto refreshVsync=[&]{
        vsyncKnown=SDL_GetRenderVSync(sys.renderer(),&confirmedVsync);
        if(!vsyncKnown)std::cerr<<"VSYNC query failed: "<<SDL_GetError()<<'\n';
    };
    auto applyDisplay=[&]{sys.setDisplayOptions(display);refreshVsync();};
    applyDisplay();
    r->setFrameColorMode(static_cast<FrameColorMode>(frameMode));
    Camera cam;bool quit=false,cull=config.cull,relative=true,showMaterials=config.materials,localLights=config.lights,steam=config.steam;
    int fogMode=config.fog;
    bool capture=false;unsigned captures=0;
    bool w=false,a=false,s=false,d=false;
    sys.setRelativeMouse(true);
    Surface overlay;overlay.create(width,height,PixelFormat::kRGBA32);
    const auto start=sys.getMillis();auto last=start,report=start;unsigned frames=0,fps=0;
    uint64_t timingStart=SDL_GetTicksNS(),endFrameNs=0,timedFrames=0;
    double averageFrameMs=0,averageEndMs=0;
    auto resetTiming=[&]{timingStart=SDL_GetTicksNS();endFrameNs=0;timedFrames=0;frames=0;report=sys.getMillis();};
    auto reportVsync=[&]{
        refreshVsync();
        std::cout<<"VSYNC requested="<<int(display.vsync)<<" confirmed="<<(vsyncKnown?std::to_string(confirmedVsync):"unknown")
                 <<" explicitDelayMs="<<(vsyncKnown&&confirmedVsync==0?0:1)<<'\n';
    };
    reportVsync();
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
                    case 'i':display.integerScaling=!display.integerScaling;display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)!=0;applyDisplay();break;
                    case 'l':display.smooth=!display.smooth;display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)!=0;applyDisplay();break;
                    case 'v':display.vsync=!display.vsync;display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)!=0;applyDisplay();resetTiming();reportVsync();break;
                    case 'u':display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)==0;applyDisplay();resetTiming();reportVsync();break;
                    case 'p':frameMode=(frameMode+1)%3;r->setFrameColorMode(static_cast<FrameColorMode>(frameMode));break;
                    case 'o':colorMode=(colorMode+1)%3;break;
                    case 'g':fogMode=(fogMode+1)%3;break;
                    case 'b':{
                        config=retro::preset(static_cast<retro::Profile>((int(config.profile)+1)%3));
                        colorMode=int(config.texture);frameMode=int(config.frame);sampling=int(config.sampling);
                        fogMode=config.fog;cull=config.cull;showMaterials=config.materials;localLights=config.lights;steam=config.steam;
                        display=config.display;display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)!=0;applyDisplay();resetTiming();reportVsync();r->setFrameColorMode(config.frame);
                        std::cout<<"Profile "<<retro::name(config.profile)<<" (resolution on next launch)\n";break;}
                    case 'k':capture=true;break;
                    case 'h':localLights=!localLights;break;
                    case 'j':steam=!steam;break;
                    case 'm':showMaterials=!showMaterials;break;
                    case 'c':cull=!cull;break;
                    case 'r':cam=Camera{};break;
                    case 'x':diagnostics=!diagnostics;cam=Camera{};std::cout<<"Diagnostic scene "<<(diagnostics?"ON":"OFF")<<'\n';break;
                    case 't':
                        if(audioError){std::cerr<<"TONE unavailable: "<<audioError.message<<'\n';break;}
                        if(toneHandle)mixer.stop(toneHandle);
                        toneFrames=audioFrames.load();toneAudible=audibleFrames.load();audioPeak.store(0);
                        toneHandle=mixer.play(beep,audio::SoundType::kEffects);
                        toneStart=sys.getMillis();tonePending=toneHandle!=0;
                        std::cout<<"TONE requested handle="<<toneHandle<<'\n';break;
                    case key::kTab:relative=!relative;sys.setRelativeMouse(relative);break;
                    default:break;
                }
            }
        }
        if(quit||sys.quitRequested())break;
        const auto now=sys.getMillis();cam.move(float(w)-float(s),float(d)-float(a),float(now-last)/1000);last=now;
        if(tonePending&&now-toneStart>=1500){
            tonePending=false;
            std::cout<<"TONE result callbackFrames="<<audioFrames.load()-toneFrames
                     <<" nonzeroFrames="<<audibleFrames.load()-toneAudible
                     <<" peak="<<audioPeak.load()<<" playing="<<mixer.isPlaying(toneHandle)<<'\n';
        }
        r->beginFrame(cam.viewProjection(float(width)/height),cam.eye,{24,29,35});
        const float seconds=float(now-start)/1000;
        material::Fog sceneFog;
        if(fogMode==1)sceneFog={{0.10f,0.12f,0.15f},2,12};
        if(fogMode==2)sceneFog={{0.10f,0.12f,0.15f},1,0,.19f};
        material::Queue queue;
        material::Material wall;wall.name="steel";wall.base=res.steel[colorMode][sampling];wall.doubleSided=!cull;
        material::Instance room;room.mesh=res.room;room.indexCount=36;
        queue.add(wall,room,seconds,sceneFog);
        material::Material brass=wall;brass.name="brass";brass.base=res.brass[colorMode][sampling];
        if(showMaterials){brass.environment=res.reflection;brass.reflection=.22f;}
        if(localLights){brass.lighting=material::Lighting::local;brass.ambient={.24f,.22f,.18f};
            brass.lights={{{-2.5f,2.8f,-1},{1,.65f,.25f},6,atmosphere::intensity({.55f,1,4,23},seconds)},{{3,2,2},{.25f,.65f,1},6,.8f}};}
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
            material::Material lamp;lamp.name="emissive panel";lamp.base=res.steel[colorMode][sampling];lamp.emissive=res.emission;lamp.uvScroll={.1f,0};lamp.animatedEmission=localLights;lamp.flicker={.4f,1,5,19};
            panel(lamp,-2.5f,2.8f,-2);
            material::Material mapped; mapped.name="lightmapped panel";mapped.base=res.brass[colorMode][sampling];mapped.lightmap=res.lightmap;
            panel(mapped,2.5f,2.8f,-2);
        }
        Vec3 forward{std::sin(cam.yaw)*std::cos(cam.pitch),std::sin(cam.pitch),-std::cos(cam.yaw)*std::cos(cam.pitch)};
        // Steam is composited over visible opaque geometry only, then glass.
        // Reuse the opaque queue's first passes (depth-equal) to evaluate
        // sphere intersection along each view ray. No extra geometry depth.
        if(diagnostics){
            r->setVolumeLights({});
            for(unsigned i=0;i<4;++i){
                DrawCall draw;draw.mesh=res.diagnostic;draw.firstIndex=i*6;draw.indexCount=6;
                draw.texture=i==0?res.ramp[colorMode][sampling]:i==3?0:res.checker[sampling];
                draw.state.cull=cull?Cull::kBack:Cull::kNone;
                if(i==3)draw.color={1,.3f,.1f,1};
                r->draw(draw);
            }
        }else{
        auto draws=queue.ordered(cam.eye,forward);
        if(steam){
            atmosphere::Steam puff{{-1.5f,1.2f+0.4f*std::sin(seconds),-1.5f},1.35f,.35f,{.55f,.6f,.65f}};
            r->setVolumeLights({atmosphere::volume(puff)});
        }else r->setVolumeLights({});
        for(const auto &draw:draws)if(draw.state.depthWrite||draw.state.depthEqual)r->draw(draw);
        if(steam){
            for(const auto &base:draws)if(base.state.depthWrite&&base.state.alphaTest==AlphaTest::kNone){
                DrawCall d;d.mesh=base.mesh;d.firstIndex=base.firstIndex;d.indexCount=base.indexCount;d.model=base.model;
                d.state.cull=base.state.cull;d.state.depthEqual=true;d.state.depthWrite=false;
                d.state.src=Blend::kOne;d.state.dst=Blend::kOneMinusSrcAlpha;d.volumeLights=true;r->draw(d);
            }
        }
        for(const auto &draw:draws)if(!draw.state.depthWrite&&!draw.state.depthEqual)r->draw(draw);
        }
        std::fill(overlay.pixels.begin(),overlay.pixels.end(),uint8_t(0));
        ++frames;if(now-report>=1000){fps=unsigned(frames*1000ull/(now-report));frames=0;report=now;}
        font::drawText(overlay,8,8,"RETROGIVA M2.6.7 | "+std::to_string(width)+"x"+std::to_string(height)+" | "+std::to_string(fps)+" FPS",{255,255,255});
        font::drawText(overlay,8,21,std::string(retro::name(static_cast<retro::Sampling>(sampling)))+" | FOG "+(fogMode==0?"OFF":fogMode==1?"LINEAR":"EXP")+" | CULL "+(cull?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,34,std::string("O: TEXTURE COLOR ")+(colorMode==0?"RGBA8888":colorMode==1?"RGB565":"RGB565 DITHER"),{255,220,160});
        font::drawText(overlay,8,47,std::string("P: FRAME COLOR ")+(frameMode==0?"RGBA8888":frameMode==1?"RGB565":"RGB565 DITHER"),{255,220,160});
        font::drawText(overlay,8,60,std::string("I: ")+(display.integerScaling?"INTEGER":"FIT")+" | L: "+(display.smooth?"SMOOTH":"PIXEL")+" | V: REQ "+(display.vsync?"ON":"OFF")+" SDL "+(vsyncKnown?std::to_string(confirmedVsync):"?"),{255,220,160});
        font::drawText(overlay,8,73,"U: FULLSCREEN / I: SCALE / L: PRESENT / V: VSYNC",{255,220,160});
        font::drawText(overlay,8,86,std::string("M: MATERIAL PANELS ")+(showMaterials?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,99,std::string("H: LIGHTS ")+(localLights?"ON":"OFF")+" | J: STEAM "+(steam?"ON":"OFF"),{255,220,160});
        font::drawText(overlay,8,height-28,"WASD MOVE / MOUSE LOOK / F FILTER / G FOG / C CULL",{255,255,255});
        font::drawText(overlay,8,height-15,"R RESET / T TONE / TAB MOUSE / ESC EXIT",{255,255,255});
        font::drawText(overlay,8,112,"B: PROFILE / K: CAPTURE | "+std::string(retro::name(config.profile)),{255,220,160});
        font::drawText(overlay,8,125,std::string("X: DIAGNOSTICS ")+(diagnostics?"ON":"OFF")+" | T: AUDIO "+(audioError?"ERROR":tonePending?"TESTING":"READY"),{255,220,160});
        font::drawText(overlay,8,138,"AUDIO FRAMES "+std::to_string(audioFrames.load())+" | PEAK "+std::to_string(audioPeak.load()),{255,220,160});
        font::drawText(overlay,8,151,"FRAME "+std::to_string(averageFrameMs).substr(0,5)+" MS | END "+std::to_string(averageEndMs).substr(0,5)+" MS",{255,220,160});
        if(diagnostics)font::drawText(overlay,8,height-42,"LEFT RAMP / RIGHT CHECKER / FLOOR MIPS / TOP BACKFACE",{255,255,255});
        if(capture)r->captureNextFrame();
        const auto endStart=SDL_GetTicksNS();
        r->endFrame(&overlay);
        endFrameNs+=SDL_GetTicksNS()-endStart;
        ++timedFrames;
        if(capture){
            capture=false;std::vector<uint8_t> pixels;
            std::filesystem::path path;
            do{path="capture-"+std::to_string(++captures)+".ppm";}while(std::filesystem::exists(path));
            if(r->takeCapture(pixels)&&retro::writePpm(path,width,height,pixels))std::cout<<"Captured "<<path.string()<<'\n';
            else std::cerr<<"Framebuffer capture failed\n";
        }
        // Do not impose a demo-side delay when SDL confirms VSync disabled.
        if(!vsyncKnown||confirmedVsync!=0)sys.delayMillis(1);
        const auto timingNow=SDL_GetTicksNS();
        if(timingNow-timingStart>=3000000000ull&&timedFrames){
            refreshVsync();
            averageFrameMs=double(timingNow-timingStart)/double(timedFrames)/1000000.0;
            averageEndMs=double(endFrameNs)/double(timedFrames)/1000000.0;
            std::cout<<std::fixed<<std::setprecision(2)
                     <<"PACING requested="<<int(display.vsync)<<" confirmed="<<(vsyncKnown?std::to_string(confirmedVsync):"unknown")
                     <<" fps="<<1000.0/averageFrameMs<<" frameMs="<<averageFrameMs<<" endFrameMs="<<averageEndMs
                     <<" frames="<<timedFrames<<'\n';
            timingStart=timingNow;endFrameNs=0;timedFrames=0;
        }
    }
    sys.setRelativeMouse(false);
    config.frame=static_cast<FrameColorMode>(frameMode);config.texture=static_cast<FrameColorMode>(colorMode);
    config.sampling=static_cast<retro::Sampling>(sampling);config.fog=fogMode;config.cull=cull;
    config.materials=showMaterials;config.lights=localLights;config.steam=steam;
    display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)!=0;config.display=display;
    retro::writeConfig(ini,config);if(auto e=ini.save())std::cerr<<e.message<<'\n';
    std::cout<<"Retrogiva demo shutdown\n";return 0;
}
}
