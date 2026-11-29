// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/retro.h"
#include <limits>
#include <algorithm>
#include <cstdint>
namespace retrogiva::retro {
reluva::gfx::TextureParams sampler(Sampling mode){
    reluva::gfx::TextureParams p;
    p.nearest=mode==Sampling::nearest||mode==Sampling::nearestMip;
    p.mipmaps=mode==Sampling::bilinearMip||mode==Sampling::trilinear||mode==Sampling::nearestMip;
    p.mipNearest=mode!=Sampling::trilinear;
    return p;
}
std::string_view name(Sampling mode){
    switch(mode){
        case Sampling::nearest:return "NEAREST";
        case Sampling::bilinear:return "BILINEAR";
        case Sampling::bilinearMip:return "BILINEAR + MIP";
        case Sampling::trilinear:return "TRILINEAR";
        case Sampling::nearestMip:return "NEAREST + MIP";
    }
    return "UNKNOWN";
}
bool validTextureSize(int width,int height,TextureLimit limit){
    if(width<=0||height<=0)return false;
    if(limit==TextureLimit::unrestricted)return true;
    int maxSize=limit==TextureLimit::retro256?256:limit==TextureLimit::retro128?128:64;
    auto powerOfTwo=[](int v){return (v&(v-1))==0;};
    return width<=maxSize&&height<=maxSize&&powerOfTwo(width)&&powerOfTwo(height);
}
PresentationRect presentationRect(Extent source,Extent output,bool integerScaling){
    if(source.width<=0||source.height<=0||output.width<=0||output.height<=0)return {};
    int w=output.width,h=output.height;
    int scale=std::min(w/source.width,h/source.height);
    if(integerScaling&&scale>=1){w=source.width*scale;h=source.height*scale;}
    else if(int64_t(w)*source.height>int64_t(h)*source.width)
        w=std::max(1,int(int64_t(h)*source.width/source.height));
    else h=std::max(1,int(int64_t(w)*source.height/source.width));
    return {(output.width-w)/2,(output.height-h)/2,w,h};
}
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
