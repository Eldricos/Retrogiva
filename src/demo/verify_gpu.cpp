// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/render_config.h"
#include "backends/platform/sdl3/sdl_system.h"
#include <iostream>
namespace retrogiva::demo {
int verifyGpu(){
    using namespace reluva;using namespace reluva::gfx;
    SdlSystem sys;if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    Renderer3D *r=nullptr;constexpr int w=64,h=64;
    if(auto e=sys.init3D(w,h,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r)return 1;
    std::cout<<"GPU: "<<r->deviceName()<<"\n";
    // Deliberately asymmetric per-pixel RGB pattern, tests orientation as
    // well as dither phase. Fullscreen quad with nearest sampling.
    std::vector<uint8_t> pixels(w*h*4);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){size_t i=(y*w+x)*4;pixels[i]=uint8_t(x*4+y);pixels[i+1]=uint8_t(y*4+x*3);pixels[i+2]=uint8_t(x*7+y*11);pixels[i+3]=255;}
    TextureParams p;p.nearest=true;p.mipmaps=false;p.clamp=true;TextureId tex=0;MeshId mesh=0;
    if(auto e=r->createTexture(w,h,pixels.data(),p,tex)){std::cerr<<e.message<<'\n';return 1;}
    std::vector<Vertex> v(4);const float q[4][4]={{-1,-1,0,1},{1,-1,1,1},{1,1,1,0},{-1,1,0,0}};
    for(int k=0;k<4;++k){v[k].pos[0]=q[k][0];v[k].pos[1]=q[k][1];v[k].uv[0]=q[k][2];v[k].uv[1]=q[k][3];v[k].normal[2]=1;std::fill_n(v[k].color,4,uint8_t(255));}
    if(auto e=r->createMesh(v,{0,1,2,0,2,3},mesh)){std::cerr<<e.message<<'\n';return 1;}
    std::vector<uint8_t> reference;bool ok=true;
    for(int mode=0;mode<3;++mode){
        if(!r->setFrameColorMode(static_cast<FrameColorMode>(mode)))return 1;
        r->beginFrame(identity(),{0,0,1},{0,0,0});DrawCall d;d.mesh=mesh;d.indexCount=6;d.texture=tex;d.state.cull=Cull::kNone;d.state.depthTest=d.state.depthWrite=false;
        r->draw(d);r->captureNextFrame();r->endFrame(nullptr);
        std::vector<uint8_t> result;if(!r->takeCapture(result)){std::cerr<<"Capture unavailable\n";return 1;}
        if(mode==0)reference=pixels;
        auto c=retro::compareFrame(reference,result,w,h,static_cast<FrameColorMode>(mode));
        std::cout<<"MODE "<<mode<<" pixels="<<c.pixels<<" mismatched="<<c.mismatched<<" maxError="<<c.maxError<<"\n";
        ok=ok&&c.valid&&c.mismatched==0;
        retro::writePpm("gpu-mode-"+std::to_string(mode)+".ppm",w,h,result);
    }
    r->destroyMesh(mesh);r->destroyTexture(tex);
    std::cout<<(ok?"GPU_VERIFY PASS":"GPU_VERIFY FAIL")<<"\n";return ok?0:1;
}
}
