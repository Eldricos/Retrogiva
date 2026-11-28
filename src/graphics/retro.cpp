// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/retro.h"
#include <limits>
namespace retrogiva::retro {
Settings settings(Profile profile){
    Settings s;
    s.sampler.mipmaps=true;
    s.sampler.mipNearest=true;
    switch(profile){
        case Profile::reference:s.width=800;s.height=600;s.color=ColorMode::rgba8888;s.sampler.mipNearest=false;break;
        case Profile::late90s:break;
        case Profile::sharp:s.color=ColorMode::rgb565;s.sampler.nearest=true;break;
    }
    return s;
}
std::string_view name(Profile p){
    switch(p){case Profile::reference:return "REFERENCE";case Profile::late90s:return "LATE 90S";case Profile::sharp:return "SHARP";}
    return "UNKNOWN";
}
namespace {
constexpr int bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
int level(uint8_t v,int max,int threshold,bool dither){
    // Round to nearest without dithering; otherwise choose adjacent levels
    // with a centered, 16-step ordered threshold in quantized-level units.
    return dither ? (int(v)*max*32+(31-2*threshold)*255)/(255*32)
                  : (int(v)*max+127)/255;
}
}
uint16_t pack565(uint8_t r,uint8_t g,uint8_t b,int x,int y,bool dither){
    const int t=bayer[unsigned(y)&3u][unsigned(x)&3u];
    return uint16_t((level(r,31,t,dither)<<11)|(level(g,63,t,dither)<<5)|level(b,31,t,dither));
}
std::array<uint8_t,3> unpack565(uint16_t v){
    return {uint8_t((((v>>11)&31)*255+15)/31),uint8_t((((v>>5)&63)*255+31)/63),uint8_t(((v&31)*255+15)/31)};
}
bool quantize(std::vector<uint8_t>& rgba,int width,int height,ColorMode mode){
    if(width<=0||height<=0||size_t(width)>std::numeric_limits<size_t>::max()/4/size_t(height)
       ||rgba.size()!=size_t(width)*size_t(height)*4)return false;
    if(mode==ColorMode::rgba8888)return true;
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        size_t i=(size_t(y)*width+x)*4;
        auto c=unpack565(pack565(rgba[i],rgba[i+1],rgba[i+2],x,y,mode==ColorMode::dither565));
        rgba[i]=c[0];rgba[i+1]=c[1];rgba[i+2]=c[2];
    }
    return true;
}
}
