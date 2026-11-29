// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/render_config.h"
#include <charconv>
#include <fstream>
#include <limits>
namespace retrogiva::retro {
namespace {
constexpr const char *section="render";
int number(const reluva::Config &c,const char *key,int fallback,int low,int high){
    auto s=c.get(section,key);int value=0;auto r=std::from_chars(s.data(),s.data()+s.size(),value);
    return r.ec==std::errc{}&&r.ptr==s.data()+s.size()&&value>=low&&value<=high?value:fallback;
}
bool dimensions(int w,int h){return (w==640&&h==480)||(w==800&&h==600);}
bool sizeOk(int w,int h,size_t bytes){return w>0&&h>0&&size_t(w)<=std::numeric_limits<size_t>::max()/4/size_t(h)&&bytes==size_t(w)*size_t(h)*4;}
}
RenderConfig preset(Profile p){
    RenderConfig c;c.profile=p;auto s=settings(p);c.width=s.width;c.height=s.height;c.frame=s.color;
    c.display.integerScaling=p!=Profile::reference;c.display.smooth=p==Profile::reference;
    c.sampling=p==Profile::reference?Sampling::trilinear:p==Profile::sharp?Sampling::nearestMip:Sampling::bilinearMip;
    return c;
}
bool valid(const RenderConfig &c){
    return dimensions(c.width,c.height)&&int(c.profile)>=0&&int(c.profile)<=2&&int(c.frame)<=2&&int(c.texture)<=2&&int(c.sampling)>=0&&int(c.sampling)<samplingCount&&c.fog>=0&&c.fog<=2;
}
RenderConfig readConfig(const reluva::Config &ini){
    auto c=preset(static_cast<Profile>(number(ini,"profile",1,0,2)));
    int w=number(ini,"width",c.width,640,800),h=number(ini,"height",c.height,480,600);
    if(dimensions(w,h)){c.width=w;c.height=h;}
    c.frame=static_cast<ColorMode>(number(ini,"frame",int(c.frame),0,2));
    c.texture=static_cast<ColorMode>(number(ini,"texture",int(c.texture),0,2));
    c.sampling=static_cast<Sampling>(number(ini,"sampling",int(c.sampling),0,samplingCount-1));
    c.fog=number(ini,"fog",c.fog,0,2);
    c.display.fullscreen=number(ini,"fullscreen",c.display.fullscreen,0,1)!=0;
    c.display.integerScaling=number(ini,"integer",c.display.integerScaling,0,1)!=0;
    c.display.smooth=number(ini,"smooth",c.display.smooth,0,1)!=0;
    c.display.vsync=number(ini,"vsync",c.display.vsync,0,1)!=0;
    c.lights=number(ini,"lights",c.lights,0,1)!=0;c.steam=number(ini,"steam",c.steam,0,1)!=0;
    c.materials=number(ini,"materials",c.materials,0,1)!=0;c.cull=number(ini,"cull",c.cull,0,1)!=0;
    return c;
}
void writeConfig(reluva::Config &ini,const RenderConfig &c){
    auto put=[&](const char *k,int v){ini.set(section,k,std::to_string(v));};
    put("profile",int(c.profile));put("width",c.width);put("height",c.height);
    put("frame",int(c.frame));put("texture",int(c.texture));put("sampling",int(c.sampling));put("fog",c.fog);
    put("fullscreen",c.display.fullscreen);put("integer",c.display.integerScaling);put("smooth",c.display.smooth);put("vsync",c.display.vsync);
    put("lights",c.lights);put("steam",c.steam);put("materials",c.materials);put("cull",c.cull);
}
bool writePpm(const std::filesystem::path &path,int w,int h,const std::vector<uint8_t>& rgba){
    if(!sizeOk(w,h,rgba.size()))return false;
    std::ofstream out(path,std::ios::binary|std::ios::trunc);if(!out)return false;
    out<<"P6\n"<<w<<" "<<h<<"\n255\n";
    for(size_t i=0;i<rgba.size();i+=4)out.write(reinterpret_cast<const char*>(rgba.data()+i),3);
    out.close();return bool(out);
}
Comparison compareFrame(const std::vector<uint8_t>& reference,const std::vector<uint8_t>& actual,int w,int h,ColorMode mode){
    Comparison c;if(!sizeOk(w,h,reference.size())||actual.size()!=reference.size()||int(mode)>2)return c;
    auto expected=reference;if(!quantize(expected,w,h,mode))return c;
    c.valid=true;c.pixels=expected.size()/4;
    for(size_t i=0;i<expected.size();i+=4){unsigned e=0;for(size_t k=0;k<3;++k)e=std::max(e,unsigned(std::abs(int(expected[i+k])-int(actual[i+k]))));c.maxError=std::max(c.maxError,e);if(e)c.mismatched++;}
    return c;
}
}
