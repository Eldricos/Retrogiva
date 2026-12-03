// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/render_config.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace retrogiva::retro;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
void presets(){
    auto a=preset(Profile::reference),b=preset(Profile::late90s),c=preset(Profile::sharp);
    check(valid(a)&&valid(b)&&valid(c),"valid presets");
    check(a.width==800&&a.sampling==Sampling::trilinear&&a.display.smooth,"reference");
    check(b.width==640&&b.frame==ColorMode::dither565&&b.display.integerScaling,"late90s");
    check(c.sampling==Sampling::nearestMip&&c.frame==ColorMode::rgb565,"sharp");
}
void config(){
    reluva::Config ini;auto c=preset(Profile::sharp);c.display.fullscreen=true;c.fog=2;c.steam=false;c.texture=ColorMode::dither565;
    writeConfig(ini,c);auto d=readConfig(ini);
    check(d.profile==c.profile&&d.display==c.display&&d.fog==2&&!d.steam&&d.texture==c.texture,"roundtrip");
    ini.set("render","vsync","0");check(!readConfig(ini).display.vsync,"uncapped config");
    ini.set("render","vsync","1");check(readConfig(ini).display.vsync,"synchronized config");
    ini.set("render","vsync","invalid");check(readConfig(ini).display.vsync,"invalid vsync fallback");
    ini.set("render","width","799");ini.set("render","sampling","9");ini.set("render","fog","1oops");
    d=readConfig(ini);check(valid(d)&&d.width==640&&d.sampling==Sampling::nearestMip&&d.fog==1,"fallback");
}
void comparison(){
    std::vector<uint8_t> a(64,128);auto b=a;quantize(b,4,4,ColorMode::dither565);
    auto c=compareFrame(a,b,4,4,ColorMode::dither565);check(c.valid&&c.pixels==16&&c.mismatched==0,"exact");
    b[0]^=1;b[3]=0;c=compareFrame(a,b,4,4,ColorMode::dither565);check(c.mismatched==1&&c.maxError==1,"error and ignore alpha");
    check(!compareFrame(a,b,5,4,ColorMode::rgb565).valid,"invalid");
}
void capture(){
    auto p=std::filesystem::current_path()/"retrogiva-capture-test.ppm";
    std::vector<uint8_t> a{1,2,3,255,4,5,6,0};
    check(writePpm(p,2,1,a),"write ppm");
    std::ifstream f(p,std::ios::binary);std::string s((std::istreambuf_iterator<char>(f)),{});f.close();std::filesystem::remove(p);
    check(s==std::string("P6\n2 1\n255\n\x01\x02\x03\x04\x05\x06"),"ppm RGB bytes");
    check(!writePpm(p,3,1,a),"reject invalid");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="presets")presets();else if(t=="config")config();else if(t=="comparison")comparison();else if(t=="capture")capture();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
