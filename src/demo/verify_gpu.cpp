// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/render_config.h"
#include "backends/platform/sdl3/sdl_system.h"
#include <iostream>
namespace retrogiva::demo {
int verifyGpuSkin(){
    using namespace reluva;using namespace reluva::gfx;
    SdlSystem sys;if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    Renderer3D* r=nullptr;constexpr int w=64,h=64;
    if(auto e=sys.init3D(w,h,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r||!r->setFrameColorMode(FrameColorMode::rgba8888))return 1;
    std::cout<<"GPU: "<<r->deviceName()<<'\n';
    std::vector<Vertex> v(4);
    const float xy[4][2]={{-.25f,-.25f},{.25f,-.25f},{.25f,.25f},{-.25f,.25f}};
    for(size_t k=0;k<4;++k){
        v[k].pos[0]=xy[k][0];v[k].pos[1]=xy[k][1];v[k].pos[2]=.5f;
        v[k].normal[0]=1;std::fill_n(v[k].color,4,uint8_t(255));
    }
    const std::vector<uint32_t> indices{0,1,2,0,2,3};
    std::vector<SkinInfluence> inf(4);
    for(auto& i:inf){i.joints={0,255,0,0};i.weights={.5f,.5f,0,0};}
    MeshId skin=0;
    if(auto e=r->createSkinnedMesh(v,indices,inf,256,skin)){std::cerr<<e.message<<'\n';return 1;}
    std::vector<Mat4> palette(256,identity());
    bool ok=true;
    auto render=[&](MeshId id,std::vector<uint8_t>& pixels,Vec3 light){
        r->beginFrame(identity(),{0,0,1},{0,0,0});
        DrawCall d;d.mesh=id;d.indexCount=6;d.state.cull=Cull::kNone;d.state.depthTest=d.state.depthWrite=false;
        d.rgbSource=ColorSource::kLighting;d.ambientLight={.25f,.25f,.25f};
        d.directedLight={.75f,.75f,.75f};d.lightDirection=light;
        r->draw(d);r->captureNextFrame();r->endFrame(nullptr);return r->takeCapture(pixels);
    };
    for(int mode=0;mode<3;++mode){
        auto ref=v;palette.assign(256,identity());Vec3 light{1,0,0};
        if(mode==1){
            palette[255][12]=.5f;
            for(auto& q:ref)q.pos[0]+=.25f;
        }else if(mode==2){
            // Both joints rotate 90 degrees about Z, but one also scales.
            auto m=identity();m[0]=0;m[1]=1;m[4]=-1;m[5]=0;
            palette[0]=m;m[1]=2;m[4]=-.5f;palette[255]=m;
            for(auto& q:ref){
                float x=q.pos[0],y=q.pos[1];q.pos[0]=-.75f*y;q.pos[1]=1.5f*x;
                q.normal[0]=0;q.normal[1]=1;
            }
            light={0,1,0};
        }
        if(auto e=r->setJointPalette(skin,palette)){std::cerr<<e.message<<'\n';return 1;}
        MeshId cpu=0;
        if(auto e=r->createMesh(ref,indices,cpu)){std::cerr<<e.message<<'\n';return 1;}
        std::vector<uint8_t> expected,actual;
        if(!render(cpu,expected,light)||!render(skin,actual,light))return 1;
        auto c=retro::compareFrame(expected,actual,w,h,FrameColorMode::rgba8888);
        size_t lit=0;for(size_t i=0;i+3<expected.size();i+=4)if(expected[i]>200)++lit;
        // A blank or accidentally unlit reference must not produce a false pass.
        bool pass=c.valid&&c.mismatched==0&&lit>100;
        std::cout<<"SKIN_MODE "<<mode<<" pixels="<<c.pixels<<" mismatched="<<c.mismatched<<" maxError="<<c.maxError<<" lit="<<lit<<'\n';
        ok=ok&&pass;r->destroyMesh(cpu);
    }
    r->destroyMesh(skin);
    std::cout<<(ok?"GPU_SKIN_VERIFY PASS":"GPU_SKIN_VERIFY FAIL")<<'\n';return ok?0:1;
}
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
