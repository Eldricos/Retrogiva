// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/retro.h"
#include <set>
#include <stdexcept>
#include <iostream>
#include <string_view>
using namespace retrogiva::retro;
void check(bool ok,const char *m){if(!ok)throw std::runtime_error(m);}
void packing(){
    check(pack565(255,0,0,0,0,false)==0xf800&&pack565(0,255,0,0,0,false)==0x07e0&&pack565(0,0,255,0,0,false)==0x001f,"channel layout");
    for(unsigned i=0;i<65536;++i){auto c=unpack565(uint16_t(i));check(pack565(c[0],c[1],c[2],0,0,false)==i,"exhaustive round trip");}
}
void dither(){
    std::set<uint16_t> values;int sum=0;
    for(int y=0;y<4;++y)for(int x=0;x<4;++x){
        auto p=pack565(128,128,128,x,y,true);
        values.insert(p);sum+=unpack565(p)[0];
        check(p==pack565(128,128,128,x+4,y+4,true),"period");
        check(pack565(0,0,0,x,y,true)==0&&pack565(255,255,255,x,y,true)==65535,"endpoints");
    }
    check(values.size()>1&&sum>=16*127&&sum<=16*129,"ordered variation and mean");
}
void buffer(){
    std::vector<uint8_t> a(64,128);for(size_t i=3;i<a.size();i+=4)a[i]=uint8_t(i);
    auto b=a;check(!quantize(a,3,4,ColorMode::rgb565)&&a==b,"reject invalid size");
    check(quantize(a,4,4,ColorMode::rgba8888)&&a==b,"reference unchanged");
    check(quantize(a,4,4,ColorMode::dither565)&&a!=b,"dither applied");
    for(size_t i=3;i<a.size();i+=4)check(a[i]==b[i],"alpha preserved");
}
void framebuffer(){
    static_assert(int(ColorMode::rgba8888)==0 && int(ColorMode::rgb565)==1 && int(ColorMode::dither565)==2);
    // Integer formula used by the GPU final pass, independently exercised for
    // every byte, channel precision and screen-space threshold.
    constexpr int threshold[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
    for(int y=0;y<4;++y)for(int x=0;x<4;++x)for(int v=0;v<256;++v){
        auto p=pack565(uint8_t(v),uint8_t(v),uint8_t(v),x,y,true);
        auto q=[&](int n){return (v*n*32+(31-2*threshold[y*4+x])*255)/8160;};
        check(((p>>11)&31)==q(31)&&((p>>5)&63)==q(63)&&(p&31)==q(31),"shader reference");
    }
}
void sampling(){
    auto a=sampler(Sampling::nearest),b=sampler(Sampling::bilinear),c=sampler(Sampling::bilinearMip),d=sampler(Sampling::trilinear),e=sampler(Sampling::nearestMip);
    check(a.nearest&&!a.mipmaps&&!b.nearest&&!b.mipmaps,"base sampling");
    check(c.mipmaps&&c.mipNearest&&!c.nearest&&d.mipmaps&&!d.mipNearest&&!d.nearest,"mip sampling");
    check(e.nearest&&e.mipmaps&&e.mipNearest,"nearest mip");
    for(int i=0;i<samplingCount;++i)check(name(static_cast<Sampling>(i))!="UNKNOWN","name");
}
void textureLimits(){
    check(validTextureSize(256,128,TextureLimit::retro256),"rectangular power of two");
    check(!validTextureSize(257,128,TextureLimit::retro256)&&!validTextureSize(192,128,TextureLimit::retro256),"limits");
    check(!validTextureSize(0,128,TextureLimit::unrestricted)&&validTextureSize(192,123,TextureLimit::unrestricted),"modern sizes");
    check(!validTextureSize(128,64,TextureLimit::retro64)&&validTextureSize(128,64,TextureLimit::retro128),"tiers");
}
void presentation(){
    auto a=presentationRect({640,480},{1920,1080},false);
    check(a.width==1440&&a.height==1080&&a.x==240&&a.y==0,"letterbox");
    auto b=presentationRect({640,480},{1920,1080},true);
    check(b.width==1280&&b.height==960&&b.x==320&&b.y==60,"integer");
    auto c=presentationRect({800,600},{320,240},true);
    check(c.width==320&&c.height==240,"small window fallback");
    auto d=presentationRect({640,480},{800,1200},false);
    check(d.width==800&&d.height==600&&d.y==300,"portrait");
    check(presentationRect({0,480},{800,600},true).width==0,"invalid");
}
void profiles(){
    auto a=settings(Profile::reference),b=settings(Profile::late90s),c=settings(Profile::sharp);
    check(a.width==800&&a.height==600&&a.color==ColorMode::rgba8888&&!a.sampler.mipNearest,"reference");
    check(b.width==640&&b.height==480&&b.color==ColorMode::dither565&&b.sampler.mipmaps&&b.sampler.mipNearest&&!b.sampler.nearest,"late90s");
    check(c.sampler.nearest&&c.color==ColorMode::rgb565,"sharp");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="packing")packing();else if(t=="dither")dither();else if(t=="buffer")buffer();else if(t=="profiles")profiles();else if(t=="framebuffer")framebuffer();else if(t=="sampling")sampling();else if(t=="textureLimits")textureLimits();else if(t=="presentation")presentation();else return 2;
    return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
