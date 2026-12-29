// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/uniform_packing.h"
#include <cstring>
#include <iostream>
using namespace reluva::gfx;
int main(){
    UniformPacker ref,reuse;reuse.setReuse(true);
    Mat4 view=identity();Vec3 eye{1,2,3};
    std::vector<DynamicLight> lights(kMaxDynamicLights),volumes(kMaxDynamicLights);
    for(size_t i=0;i<lights.size();++i){
        lights[i].origin={float(i),-float(i),.25f};lights[i].radius=float(i+1);
        lights[i].color={.2f,.4f,.6f};volumes[i]=lights[i];volumes[i].fog=.75f;
    }
    DrawCall d;
    for(int n=0;n<512;++n){
        if(n%7==0){view[12]=float(n);eye={float(n),-0.f,1};ref.invalidateView();reuse.invalidateView();}
        if(n%11==0){lights.resize(size_t(n)% (kMaxDynamicLights+1));volumes.resize(size_t(n+3)%(kMaxDynamicLights+1));
            if(!lights.empty())lights[0].radius=float(n+2);
            if(!volumes.empty())volumes[0].fog=float(n)*.01f;
            ref.invalidateLights();reuse.invalidateLights();}
        if(n%31==0){reuse.setReuse(false);reuse.setReuse(true);}
        d.time=float(n)*.125f;d.model[12]=float(n);d.color={.1f,.2f,.3f,1};
        d.vertexLightCount=n%9-1;d.rgbSource=n%3==0?ColorSource::kShadow:ColorSource::kLighting;
        d.shadowReach=float(n);d.shadowStrength=.3f;d.shadowMax=.4f;d.shadowLight={1,2,3};
        for(size_t k=0;k<d.vertexLights.size();++k){auto& l=d.vertexLights[k];l.position={float(n),float(k),1};l.radius=float(k+1);l.color={.2f,.5f,.7f};l.cylinder=(n&1)!=0;}
        d.deforms[0].type=n%2?Deform::Type::kBulge:Deform::Type::kMove;
        d.deforms[0].width=float(n);d.deforms[0].height=.3f;d.deforms[0].speed=.7f;d.deforms[0].vector={2,3,4};
        d.dynamicLights=n%4==1;d.dynamicLightsTextured=n%4==2;d.volumeLights=n%4==3;
        d.texture=n%5==0?123:0;d.fogOverlay=(n&1)!=0;d.fogDensity=.25f;d.fogNear=float(n);
        d.fogDepth=float(n%3);d.alphaRef=.3f;d.tableFog=float(n%5);d.vertexFog=(n&2)!=0;
        auto a=ref.vertex(d,view,eye);auto b=reuse.vertex(d,view,eye);
        if(std::memcmp(&a,&b,sizeof(a))!=0){std::cerr<<"vertex mismatch "<<n<<'\n';return 1;}
        auto c=ref.fragment(d,eye,lights,volumes,123,1.2f,FrameColorMode::rgb565,1,2);
        auto e=reuse.fragment(d,eye,lights,volumes,123,1.2f,FrameColorMode::rgb565,1,2);
        if(std::memcmp(&c,&e,sizeof(c))!=0){std::cerr<<"fragment mismatch "<<n<<'\n';return 2;}
    }
    std::cout<<"UNIFORM PACKING TEST PASS\n";return 0;
}
