// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/scene_viewer.h"
#include "world/indoor_world.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "graphics/render_config.h"
#include "graphics/font.h"
#include <algorithm>
#include <iostream>
namespace retrogiva::viewer {
int run(const std::filesystem::path &path){
    assets::StaticAsset a;std::string error;
    if(!load(path,a,error)){std::cerr<<error<<'\n';return 1;}
    for(const auto &w:a.surfaces.warnings)std::cout<<"WARNING "<<w<<'\n';
    world::IndoorWorld indoor;
    bool worldValid=world::build(a.scene,indoor,error);
    if(!worldValid)std::cerr<<"WORLD WARNING "<<error<<" (unrestricted rendering)\n";
    auto authoredLights=world::sceneLights(a.scene,indoor);
    world::RoomId currentRoom=world::noRoom;
    reluva::Config ini;ini.load("retrogiva.ini");auto config=retro::readConfig(ini);
    reluva::SdlSystem sys;
    if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva - imported scene");
    Renderer3D *r=nullptr;
    if(auto e=sys.init3D(config.width,config.height,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r)return 1;
    Resources res(*r);
    if(!res.upload(a,error)){std::cerr<<error<<'\n';return 1;}
    std::cout<<"SCENE PASS GPU="<<r->deviceName()<<" meshes="<<res.meshCount()<<" textures="<<res.textureCount()<<" primitives="<<res.instances()<<" objects="<<a.scene.objects.size()<<'\n';
    auto cam=cameraFor(a.scene);auto display=config.display;sys.setDisplayOptions(display);
    r->setFrameColorMode(config.frame);int color=int(config.frame);
    bool quit=false,relative=true,w=false,s=false,l=false,d=false,up=false,down=false;
    bool lightmaps=true,cull=true,fog=false,capture=false,optimize=false,dynamicLights=true;unsigned captures=0,frames=0,fps=0;
    sys.setRelativeMouse(true);
    reluva::Surface overlay;overlay.create(config.width,config.height,reluva::PixelFormat::kRGBA32);
    auto start=sys.getMillis(),last=start,report=start;
    while(!quit&&!sys.quitRequested()){
        reluva::Event e;
        while(sys.pollEvent(e)){
            if(e.type==reluva::EventType::kQuit||e.type==reluva::EventType::kReturnToLauncher)quit=true;
            if(e.type==reluva::EventType::kFocusLost)w=s=l=d=up=down=false;
            if(e.type==reluva::EventType::kMouseMove&&relative)cam.turn(e.moveX*.0025f,-e.moveY*.0025f);
            if(e.type==reluva::EventType::kKeyDown||e.type==reluva::EventType::kKeyUp){
                bool pressed=e.type==reluva::EventType::kKeyDown;
                switch(e.key){case 'w':w=pressed;break;case 's':s=pressed;break;case 'a':l=pressed;break;case 'd':d=pressed;break;case 'e':up=pressed;break;case 'q':down=pressed;break;default:break;}
                if(pressed&&!e.repeat)switch(e.key){
                    case reluva::key::kEscape:quit=true;break;
                    case reluva::key::kTab:relative=!relative;sys.setRelativeMouse(relative);break;
                    case 'r':cam.reset();currentRoom=world::noRoom;break;
                    case 'm':lightmaps=!lightmaps;break;
                    case 'v':optimize=!optimize;break;
                    case 'h':dynamicLights=!dynamicLights;break;
                    case 'c':cull=!cull;break;
                    case 'g':fog=!fog;break;
                    case 'p':color=(color+1)%3;r->setFrameColorMode(static_cast<FrameColorMode>(color));break;
                    case 'k':capture=true;break;
                    case 'u':display.fullscreen=(SDL_GetWindowFlags(sys.window())&SDL_WINDOW_FULLSCREEN)==0;sys.setDisplayOptions(display);break;
                    default:break;
                }
            }
        }
        if(quit||sys.quitRequested())break;
        auto now=sys.getMillis();cam.move(float(w)-float(s),float(d)-float(l),float(up)-float(down),float(now-last)/1000);last=now;
        auto nextRoom=indoor.locate(cam.eye,currentRoom);
        if(nextRoom!=currentRoom){
            currentRoom=nextRoom;
            const auto *room=indoor.find(currentRoom);
            std::cout<<"ROOM CAMERA "<<(room?room->name:"outside")<<'\n';
        }
        material::Fog f;if(fog)f={{.10f,.12f,.15f},2,20};
        auto vp=cam.viewProjection(float(config.width)/config.height);
        world::Visibility vis;
        std::vector<uint8_t> mask;
        size_t visibleNodes=a.scene.renderInstances.size();
        if(optimize&&worldValid){
            vis=world::visibleRooms(indoor,currentRoom,cam.eye,vp);
            // Full fallback outside/ambiguous/invalid, including frustum filter.
            if(!vis.unrestricted){
                mask.assign(a.scene.nodes.size(),1);visibleNodes=0;
                for(auto k:a.scene.renderInstances){
                    const auto &n=a.scene.nodes[k];
                    // Unassigned nodes always survive; room-tagged geometry
                    // outside its own helper is also preserved conservatively.
                    auto id=indoor.nodeRooms[k];const auto *r=indoor.find(id);
                    bool contained=r&&n.hasBounds;
                    if(contained)for(unsigned c=0;c<8;++c){
                        Vec3 p{};for(int j=0;j<3;++j)p[j]=(c&(1u<<j))?n.maximum[j]:n.minimum[j];
                        if(!r->boundary.contains(p,.02)){contained=false;break;}
                    }
                    if(contained)mask[k]=uint8_t(vis.includes(id)&&world::intersectsFrustum(vp,n.minimum,n.maximum));
                    if(mask[k])++visibleNodes;
                }
            }
        }
        size_t activeLights=0;
        auto draws=res.draws(cam.eye,cam.forward(),float(now-start)/1000,f,lightmaps,cull,mask,
            dynamicLights?std::span<const world::SceneLight>(authoredLights):std::span<const world::SceneLight>{},&indoor,&activeLights);
        r->beginFrame(vp,cam.eye,{24,29,35});
        for(const auto &draw:draws)r->draw(draw);
        ++frames;if(now-report>=1000){fps=unsigned(frames*1000ull/(now-report));frames=0;report=now;}
        std::fill(overlay.pixels.begin(),overlay.pixels.end(),uint8_t(0));
        reluva::font::drawText(overlay,8,8,"RETROGIVA M4.6 | "+std::to_string(fps)+" FPS | DRAWS "+std::to_string(draws.size()),{255,255,255});
        reluva::font::drawText(overlay,8,21,std::string("M LIGHTMAPS ")+(lightmaps?"ON":"OFF")+" | G FOG "+(fog?"ON":"OFF")+" | C CULL "+(cull?"ON":"OFF"),{255,220,160});
        const auto *room=indoor.find(currentRoom);
        reluva::font::drawText(overlay,8,34,std::string("ROOM ")+(worldValid?(room?room->name:"OUTSIDE"):"INVALID WORLD") ,{255,220,160});
        reluva::font::drawText(overlay,8,47,std::string("V VIS ")+(optimize?(vis.unrestricted?"FALLBACK":"ON"):"OFF")+" | ROOMS "+std::to_string(vis.unrestricted?indoor.rooms.size():vis.rooms.size())+"/"+std::to_string(indoor.rooms.size()),{255,220,160});
        reluva::font::drawText(overlay,8,60,"NODES "+std::to_string(visibleNodes)+"/"+std::to_string(a.scene.renderInstances.size()),{255,220,160});
        reluva::font::drawText(overlay,8,73,std::string("H LIGHTS ")+(dynamicLights?"ON":"OFF")+" | SOURCES "+std::to_string(authoredLights.size())+" | MAX/DRAW "+std::to_string(activeLights),{255,220,160});
        reluva::font::drawText(overlay,8,config.height-28,"WASD FLY / Q E DOWN UP / MOUSE LOOK / R RESET",{255,255,255});
        reluva::font::drawText(overlay,8,config.height-15,"P COLOR / K CAPTURE / U FULLSCREEN / TAB / ESC",{255,255,255});
        if(capture)r->captureNextFrame();
        r->endFrame(&overlay);
        if(capture){
            capture=false;std::vector<uint8_t> pixels;std::filesystem::path p;
            do{p="scene-capture-"+std::to_string(++captures)+".ppm";}while(std::filesystem::exists(p));
            if(r->takeCapture(pixels)&&retro::writePpm(p,config.width,config.height,pixels))std::cout<<"Captured "<<p.string()<<'\n';else std::cerr<<"Capture failed\n";
        }
        if(display.vsync)sys.delayMillis(1);
    }
    sys.setRelativeMouse(false);return 0;
}
}
