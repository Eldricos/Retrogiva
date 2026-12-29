// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/render_config.h"
#include "graphics/material.h"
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

// Compare real GPU captures with sampler reuse on/off, including pipeline,
// texture and sampler changes, fallback, skinning, pass reset and MSAA.
int verifyGpuSamplers(){
    using namespace reluva;using namespace reluva::gfx;
    SdlSystem sys;if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    Renderer3D* r=nullptr;constexpr int w=64,h=64;
    if(auto e=sys.init3D(w,h,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r||!r->setSamplerReuse(true)){
        std::cerr<<"GPU_SAMPLER_VERIFY unsupported audited Vulkan path\n";return 1;
    }
    r->setSamplerReuse(false);
    std::cout<<"GPU: "<<r->deviceName()<<'\n';
    TextureParams params;params.nearest=true;params.mipmaps=false;params.clamp=true;
    const uint8_t red[]={255,0,0,255},green[]={0,255,0,255};
    TextureId a=0,b=0,c=0;MeshId mesh=0,skin=0;
    if(r->createTexture(1,1,red,params,a))return 1;
    if(r->createTexture(1,1,green,params,b))return 1;
    params.nearest=false;
    if(r->createTexture(1,1,green,params,c))return 1;
    std::vector<Vertex> v(4);const float xy[4][4]={{-1,-1,0,1},{1,-1,1,1},{1,1,1,0},{-1,1,0,0}};
    for(size_t k=0;k<4;++k){
        v[k].pos[0]=xy[k][0];v[k].pos[1]=xy[k][1];v[k].pos[2]=.5f;
        v[k].uv[0]=xy[k][2];v[k].uv[1]=xy[k][3];v[k].normal[2]=1;
        std::fill_n(v[k].color,4,uint8_t(255));
    }
    const std::vector<uint32_t> indices{0,1,2,0,2,3};
    if(r->createMesh(v,indices,mesh))return 1;
    std::vector<SkinInfluence> influences(4);
    for(auto& i:influences){i.joints={0,0,0,0};i.weights={1,0,0,0};}
    if(r->createSkinnedMesh(v,indices,influences,1,skin))return 1;
    if(r->setJointPalette(skin,{identity()}))return 1;
    bool ok=true;
    const auto render=[&](bool reuse,std::vector<uint8_t>& pixels,SubmissionTiming& counts){
        if(!r->setSamplerReuse(reuse)||!r->setSubmissionProfiling(true))return false;
        r->beginFrame(identity(),{0,0,1},{0,0,0});
        DrawCall d;d.mesh=mesh;d.indexCount=6;d.state.cull=Cull::kNone;
        d.state.depthTest=d.state.depthWrite=false;
        auto tile=[&](int n,TextureId t,MeshId m,bool depth){
            r->setViewport((n%4)*16,(n/4)*32,16,32);
            d.texture=t;d.mesh=m;d.state.depthTest=depth;r->draw(d);
        };
        tile(0,a,mesh,false);tile(1,a,mesh,false); // same pipeline
        tile(2,a,skin,false); // compatible fragment layout, different vertex shader
        tile(3,b,mesh,false);
        r->clearDepth(); // must bind again in a new pass
        tile(4,b,mesh,false);tile(5,b,mesh,true); // same resource, new pipeline
        tile(6,c,mesh,true); // different texture and sampler
        tile(7,0,mesh,true); // white fallback
        counts=r->submissionTiming();
        r->setSubmissionProfiling(false);
        r->captureNextFrame();r->endFrame(nullptr);
        return r->takeCapture(pixels);
    };
    for(int samples:{1,4}){
        const int actual=r->setMultisampling(samples);
        if(samples==4&&actual==1){std::cout<<"SAMPLER MSAA unavailable\n";continue;}
        for(float gamma:{1.f,1.2f}){
            r->setGamma(gamma);
            std::vector<uint8_t> reference,reused;
            SubmissionTiming refCounts,fastCounts;
            if(!render(false,reference,refCounts)||!render(true,reused,fastCounts))return 1;
            const auto comparison=retro::compareFrame(reference,reused,w,h,FrameColorMode::rgba8888);
            // Nonblank reference with all three known colours prevents a false pass.
            size_t reds=0,greens=0,whites=0;
            for(size_t i=0;i+3<reference.size();i+=4){
                const auto R=reference[i],G=reference[i+1],B=reference[i+2];
                if(R>200&&G<20&&B<20)++reds;
                if(G>200&&R<20&&B<20)++greens;
                if(R>200&&G>200&&B>200)++whites;
            }
            const bool pass=comparison.valid&&comparison.mismatched==0&&reds>100&&greens>100&&whites>100&&
                refCounts.samplerBinds==8&&refCounts.samplerSkipSamePipeline==0&&refCounts.samplerSkipAcrossPipeline==0&&
                fastCounts.samplerBinds==5&&fastCounts.samplerSkipSamePipeline==1&&fastCounts.samplerSkipAcrossPipeline==2&&
                refCounts.pipelineBinds==fastCounts.pipelineBinds;
            std::cout<<"SAMPLER_VERIFY samples="<<actual<<" gamma="<<gamma<<" mismatched="<<comparison.mismatched
                <<" referenceBinds="<<refCounts.samplerBinds<<" reusedBinds="<<fastCounts.samplerBinds
                <<" sameSkips="<<fastCounts.samplerSkipSamePipeline<<" acrossSkips="<<fastCounts.samplerSkipAcrossPipeline
                <<" "<<(pass?"PASS":"FAIL")<<'\n';
            ok=ok&&pass;
        }
    }
    r->setSamplerReuse(false);
    r->destroyMesh(skin);r->destroyMesh(mesh);r->destroyTexture(a);r->destroyTexture(b);r->destroyTexture(c);
    std::cout<<(ok?"GPU_SAMPLER_VERIFY PASS":"GPU_SAMPLER_VERIFY FAIL")<<'\n';return ok?0:1;
}

// Reference versus reused uniform packing on actual GPU; no sampler reuse.
int verifyGpuUniforms(){
    using namespace reluva;using namespace reluva::gfx;
    SdlSystem sys;if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    Renderer3D* r=nullptr;constexpr int w=64,h=64;
    if(auto e=sys.init3D(w,h,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r||!r->setSamplerReuse(false))return 1;
    std::vector<Vertex> v(4);
    const float xy[4][2]={{-1,-1},{1,-1},{1,1},{-1,1}};
    for(size_t i=0;i<4;++i){
        v[i].pos[0]=xy[i][0];v[i].pos[1]=xy[i][1];v[i].pos[2]=.5f;
        v[i].normal[2]=1;std::fill_n(v[i].color,4,uint8_t(255));
    }
    MeshId mesh=0;if(r->createMesh(v,{0,1,2,0,2,3},mesh))return 1;
    std::vector<DynamicLight> lights(2),volumes(1);
    lights[0].origin={0,0,1};lights[0].radius=4;lights[0].color={.7f,.1f,.2f};
    lights[1].origin={1,0,1};lights[1].radius=3;lights[1].color={.1f,.5f,.2f};
    volumes[0]=lights[0];volumes[0].fog=.25f;
    auto render=[&](bool reuse,std::vector<uint8_t>& pixels){
        if(!r->setUniformReuse(reuse))return false;
        r->setDynamicLights(lights);r->setVolumeLights(volumes);
        r->beginFrame(identity(),{0,0,1},{0,0,0});
        DrawCall d;d.mesh=mesh;d.indexCount=6;d.state.cull=Cull::kNone;
        d.state.depthTest=d.state.depthWrite=false;
        auto tile=[&](int n){r->setViewport((n%4)*16,(n/4)*32,16,32);r->draw(d);};
        d.color={1,.2f,.2f,1};d.time=.25f;tile(0);
        d.rgbSource=ColorSource::kLighting;d.ambientLight={.4f,.4f,.4f};d.vertexLightCount=2;
        d.vertexLights[0].position={0,0,1};d.vertexLights[0].radius=3;d.vertexLights[0].color={.5f,.5f,.5f};
        d.vertexLights[1]=d.vertexLights[0];tile(1);
        d.vertexLightCount=0;d.rgbSource=ColorSource::kConstant;d.color={.2f,1,.2f,1};tile(2);
        d.dynamicLights=true;tile(3);
        r->clearDepth();
        auto view=identity();view[12]=.1f;r->setView(view,{.5f,0,1});
        d.dynamicLights=false;d.dynamicLightsTextured=true;tile(4);
        r->setDynamicLights({lights[0]});tile(5);
        d.volumeLights=true;tile(6);
        d.volumeLights=d.dynamicLightsTextured=false;d.color={.2f,.2f,1,1};tile(7);
        r->captureNextFrame();r->endFrame(nullptr);return r->takeCapture(pixels);
    };
    bool ok=true;
    for(float gamma:{1.f,1.2f}){
        r->setGamma(gamma);
        std::vector<uint8_t> reference,reused;
        if(!render(false,reference)||!render(true,reused))return 1;
        auto c=retro::compareFrame(reference,reused,w,h,FrameColorMode::rgba8888);
        size_t lit=0;for(size_t i=0;i+3<reference.size();i+=4)
            if(reference[i]>100||reference[i+1]>100||reference[i+2]>100)++lit;
        const bool pass=c.valid&&c.mismatched==0&&lit>100;
        std::cout<<"UNIFORM_VERIFY gamma="<<gamma<<" mismatched="<<c.mismatched<<" lit="<<lit<<" "<<(pass?"PASS":"FAIL")<<'\n';
        ok=ok&&pass;
    }
    r->setUniformReuse(false);r->destroyMesh(mesh);
    std::cout<<(ok?"GPU_UNIFORM_VERIFY PASS":"GPU_UNIFORM_VERIFY FAIL")<<'\n';return ok?0:1;
}

int verifyGpuScheduling(){
    using namespace reluva;using namespace reluva::gfx;using namespace retrogiva::material;
    SdlSystem sys;if(auto e=sys.init()){std::cerr<<e.message<<'\n';return 1;}
    Renderer3D* r=nullptr;constexpr int w=128,h=96;
    if(auto e=sys.init3D(w,h,r)){std::cerr<<e.message<<'\n';return 1;}
    if(!r||!r->setSamplerReuse(false)||!r->setUniformReuse(false))return 1;
    TextureParams params;params.nearest=true;params.mipmaps=false;
    const uint8_t red[]={100,30,20,255},light[]={128,128,128,255};
    TextureId base=0,lm=0;MeshId mesh=0;
    if(r->createTexture(1,1,red,params,base)||r->createTexture(1,1,light,params,lm))return 1;
    std::vector<Vertex> v(4);const float xy[4][2]={{-.16f,-.16f},{.16f,-.16f},{.16f,.16f},{-.16f,.16f}};
    for(size_t i=0;i<4;++i){v[i].pos[0]=xy[i][0];v[i].pos[1]=xy[i][1];v[i].pos[2]=.5f;v[i].normal[2]=1;std::fill_n(v[i].color,4,uint8_t(255));}
    if(r->createMesh(v,{0,1,2,0,2,3},mesh))return 1;
    Material m;m.name="schedule";m.base=base;m.lightmap=lm;m.doubleSided=true;
    Material alpha=m;alpha.lightmap=0;alpha.surface=SurfaceMode::translucent;alpha.tint={.1f,1,.2f,.5f};
    Queue q;ScheduleStats stats;const auto vp=identity();
    const Fog fog{{.1f,.2f,.3f},.1f,3.f};
    auto add=[&](const Material& mat,float x,float y,bool bounded){
        Instance i;i.mesh=mesh;i.indexCount=6;i.model[12]=x;i.model[13]=y;i.center={x,y,.5f};
        auto rect=bounded?projectBounds({-.16f,-.16f,.5f},{.16f,.16f,.5f},i.model,vp,w,h):ScreenBounds{};
        return q.add(mat,i,0,fog,rect);
    };
    // Disjoint first pair, overlapping/coplanar next groups, unknown barrier,
    // transparent last. Fog/lightmap layers are kept in per-group order.
    if(!add(m,-.65f,-.5f,true)||!add(m,.65f,-.5f,true)||!add(m,0,.5f,true)||
       !add(m,.05f,.5f,true)||!add(m,-.05f,.5f,false)||!add(alpha,0,.5f,true))return 1;
    const auto reference=q.ordered({}, {0,0,-1}),scheduled=q.ordered({}, {0,0,-1},&stats);
    if(stats.groupedGroups<2||reference.size()!=scheduled.size())return 1;
    auto render=[&](const std::vector<DrawCall>& calls,std::vector<uint8_t>& pixels,SubmissionTiming& timing){
        if(!r->setSubmissionProfiling(true))return false;
        r->beginFrame(vp,{0,0,1},{0,0,0});
        for(const auto& d:calls)r->draw(d);
        timing=r->submissionTiming();r->setSubmissionProfiling(false);
        r->captureNextFrame();r->endFrame(nullptr);return r->takeCapture(pixels);
    };
    bool ok=true;
    for(int samples:{1,4}){
        const int actual=r->setMultisampling(samples);
        if(samples==4&&actual==1){std::cout<<"SCHEDULE MSAA unavailable\n";continue;}
        std::vector<uint8_t> a,b;SubmissionTiming ta,tb;
        if(!render(reference,a,ta)||!render(scheduled,b,tb))return 1;
        const auto c=retro::compareFrame(a,b,w,h,FrameColorMode::rgba8888);
        size_t lit=0;for(size_t j=0;j+3<a.size();j+=4)if(a[j]||a[j+1]||a[j+2])++lit;
        const bool pass=c.valid&&c.mismatched==0&&lit>100&&ta.samplerBinds==reference.size()&&tb.samplerBinds==scheduled.size()&&tb.pipelineBinds<ta.pipelineBinds;
        std::cout<<"SCHEDULE_VERIFY samples="<<actual<<" mismatched="<<c.mismatched<<" referenceBinds="<<ta.pipelineBinds<<" scheduledBinds="<<tb.pipelineBinds<<" grouped="<<stats.groupedGroups<<" "<<(pass?"PASS":"FAIL")<<'\n';
        ok=ok&&pass;
    }
    r->destroyMesh(mesh);r->destroyTexture(base);r->destroyTexture(lm);
    std::cout<<(ok?"GPU_SCHEDULE_VERIFY PASS":"GPU_SCHEDULE_VERIFY FAIL")<<'\n';return ok?0:1;
}
}
