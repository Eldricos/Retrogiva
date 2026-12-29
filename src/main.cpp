// SPDX-License-Identifier: GPL-3.0-or-later
#include <iostream>
#include <string_view>
#include "common/headless_system.h"
#if RETROGIVA_HAS_SDL3
#include "viewer/scene_viewer.h"
#include "backends/platform/sdl3/sdl_system.h"
#include "backends/graphics/sdl3/sdl_compute.h"
#include "graphics/gpu_compute.h"
#include "audio/mixer.h"
#endif

#if RETROGIVA_HAS_SDL3
namespace retrogiva::demo {int run(int width,int height); int verifyGpu(); int verifyGpuSkin(); int verifyGpuSamplers(); int verifyGpuUniforms(); int verifyGpuScheduling(); }
namespace {
int runPlatform(bool smoke) {
    reluva::SdlSystem sys;
    if(auto err=sys.init()) {std::cerr<<err.message<<'\n';return 1;}
    sys.setWindowTitle("Retrogiva");
    reluva::gfx::setComputeFactory(reluva::makeSdlCompute);
    if(auto err=sys.initGraphics(640,480,reluva::PixelFormat::kRGBA32)){
        reluva::gfx::setComputeFactory({});std::cerr<<err.message<<'\n';return 1;
    }
    reluva::Surface surface;surface.create(640,480,reluva::PixelFormat::kRGBA32);
    for(size_t i=0;i<surface.pixels.size();i+=4){
        surface.pixels[i]=24;surface.pixels[i+1]=32;surface.pixels[i+2]=40;surface.pixels[i+3]=255;
    }
    reluva::audio::Mixer mixer(sys.audioRate());
    auto audioError=reluva::audio::startMixerOutput(sys,mixer);
    if(audioError)std::cerr<<"Audio unavailable: "<<audioError.message<<'\n';
    if(smoke && audioError){sys.stopAudio();reluva::gfx::setComputeFactory({});return 1;}
    bool quit=false;
    do {
        reluva::Event event;
        while(sys.pollEvent(event)){
            if(event.type==reluva::EventType::kQuit || event.type==reluva::EventType::kReturnToLauncher ||
               (event.type==reluva::EventType::kKeyDown && event.key==reluva::key::kEscape))quit=true;
        }
        if(sys.quitRequested())quit=true;
        if(!quit)sys.updateScreen(surface);
        sys.delayMillis(smoke?30:8);
    }while(!quit&&!smoke);
    sys.stopAudio(); // mixer must outlive the callback
    reluva::gfx::setComputeFactory({});
    return 0;
}
}
#endif

int main(int argc,char **argv){
    const std::string_view arg=argc==2?argv[1]:"";
    if(argc==2&&arg=="--version"){std::cout<<"Retrogiva 0.1.0-dev\n";return 0;}
    if(argc==2&&arg=="--backend"){
#if RETROGIVA_HAS_SDL3
        std::cout<<"SDL3\n";
#else
        std::cout<<"headless\n";
#endif
        return 0;
    }
#if RETROGIVA_HAS_SDL3
    if(argc>1&&std::string_view(argv[1])=="--benchmark"){
        if(argc<9||argc>15){std::cerr<<"Usage: retrogiva --benchmark scene.glb avatar.glb 640x480|800x600 off|on warmupSeconds seconds output.csv [spawn|sweep [queue-fresh|queue-reuse [pipeline-fast|pipeline-map [sampler-off|sampler-on [uniform-off|uniform-on [schedule-off|schedule-on]]]]]]\n";return 2;}
        const std::string_view args[]={argv[4],argv[5],argv[6],argv[7],argv[8],argc>=10?argv[9]:"spawn",argc>=11?argv[10]:"queue-reuse",argc>=12?argv[11]:"pipeline-fast",argc>=13?argv[12]:"sampler-off",argc>=14?argv[13]:"uniform-off",argc==15?argv[14]:"schedule-off"};
        retrogiva::benchmark::Options bench;std::string error;
        if(!retrogiva::benchmark::parse(args,bench,error)){std::cerr<<error<<'\n';return 2;}
        const int result=retrogiva::viewer::run(argv[2],true,argv[3],true,false,false,&bench);
        if(result==0)std::cout<<"BENCHMARK EXIT PASS"<<std::endl;
        return result;
    }
    if(argc==4&&std::string_view(argv[1])=="--gameplay")return retrogiva::viewer::run(argv[2],true,argv[3],true);
    if(argc==4&&std::string_view(argv[1])=="--character")return retrogiva::viewer::run(argv[2],true,argv[3]);
    if(argc==3&&std::string_view(argv[1])=="--walk")return retrogiva::viewer::run(argv[2],true);
    if(argc==3&&std::string_view(argv[1])=="--spatial-audio")return retrogiva::viewer::run(argv[2],false,{},false,false,true);
    if(argc==3&&std::string_view(argv[1])=="--particles")return retrogiva::viewer::run(argv[2],false,{},false,true);
    if(argc==3&&std::string_view(argv[1])=="--scene")return retrogiva::viewer::run(argv[2]);
    if(argc==1||(argc==2&&arg=="--demo"))return retrogiva::demo::run(0,0);
    if(argc==2&&arg=="--demo-640")return retrogiva::demo::run(640,480);
    if(argc==2&&arg=="--gpu-verify")return retrogiva::demo::verifyGpu();
    if(argc==2&&arg=="--gpu-skin-verify")return retrogiva::demo::verifyGpuSkin();
    if(argc==2&&arg=="--gpu-sampler-verify")return retrogiva::demo::verifyGpuSamplers();
    if(argc==2&&arg=="--gpu-uniform-verify")return retrogiva::demo::verifyGpuUniforms();
    if(argc==2&&arg=="--gpu-schedule-verify")return retrogiva::demo::verifyGpuScheduling();
    if(argc==2&&arg=="--demo-800")return retrogiva::demo::run(800,600);
    if(argc==2&&arg=="--platform-smoke")return runPlatform(true);
#else
    if(argc==1){std::cout<<"Retrogiva headless bootstrap.\n";return 0;}
#endif
    std::cerr<<"Usage: retrogiva [--version|--backend";
#if RETROGIVA_HAS_SDL3
    std::cerr<<"|--demo|--demo-640|--demo-800|--gpu-verify|--gpu-skin-verify|--gpu-sampler-verify|--gpu-uniform-verify|--gpu-schedule-verify|--platform-smoke|--spatial-audio file.glb|--particles file.glb|--scene file.glb|--walk file.glb|--character scene.glb avatar.glb|--gameplay scene.glb avatar.glb|--benchmark scene.glb avatar.glb resolution visibility warmup seconds output.csv";
#endif
    std::cerr<<"]\n";return 2;
}
