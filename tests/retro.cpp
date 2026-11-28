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
void profiles(){
    auto a=settings(Profile::reference),b=settings(Profile::late90s),c=settings(Profile::sharp);
    check(a.width==800&&a.height==600&&a.color==ColorMode::rgba8888&&!a.sampler.mipNearest,"reference");
    check(b.width==640&&b.height==480&&b.color==ColorMode::dither565&&b.sampler.mipmaps&&b.sampler.mipNearest&&!b.sampler.nearest,"late90s");
    check(c.sampler.nearest&&c.color==ColorMode::rgb565,"sharp");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="packing")packing();else if(t=="dither")dither();else if(t=="buffer")buffer();else if(t=="profiles")profiles();else return 2;
    return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
