// SPDX-License-Identifier: GPL-3.0-or-later
#include "graphics/gfx3d.h"
#include "graphics/gpu_compute.h"
#include "graphics/draw.h"
#include "graphics/palette.h"
#include "graphics/cursor.h"
#include "graphics/font.h"
#include "graphics/truetype.h"
#include "graphics/soft3d/view3d.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace reluva;
namespace {
void check(bool ok,const char *msg){if(!ok)throw std::runtime_error(msg);}
bool near(float a,float b){return std::abs(a-b)<1e-5f;}
void matrices(){
    using namespace gfx;
    auto t=identity();t[12]=3;t[13]=-2;t[14]=5;
    auto s=identity();s[0]=2;s[5]=3;s[10]=4;
    auto p=transformPoint(multiply(t,s),{1,2,3});
    check(near(p[0],5)&&near(p[1],4)&&near(p[2],17),"column-major composition");
    auto view=lookAlong({3,4,5},{0,0,-1},{0,1,0});
    p=transformPoint(view,{3,4,5});check(near(p[0],0)&&near(p[1],0)&&near(p[2],0),"eye origin");
    p=transformPoint(view,{3,4,2});check(near(p[2],-3),"forward depth");
    auto proj=perspective(1.57079632679f,2,1,100);
    check(near(transformPoint(proj,{0,0,-1})[2],0)&&near(transformPoint(proj,{0,0,-100})[2],1),"depth 0..1");
    p=transformPoint(proj,{2,1,-1});check(near(p[0],1)&&near(p[1],1),"aspect/FOV");
}
void waves(){
    gfx::Wave w;w.amplitude=2;w.base=3;w.frequency=1;
    check(near(gfx::evaluate(w,0.25f),5),"sine");
    w.func=gfx::WaveFunc::kTriangle;check(near(gfx::evaluate(w,0.75f),1),"triangle");
    w.func=gfx::WaveFunc::kSquare;check(near(gfx::evaluate(w,0.5f),1),"square");
    w.func=gfx::WaveFunc::kSawtooth;check(near(gfx::evaluate(w,-0.25f),4.5f),"negative phase");
    gfx::DynamicLight light;light.origin={0,0,0};light.radius=2;
    check(near(gfx::volumeGlow({-3,0,0},{3,0,0},light),1),"volume glow centre");
    check(near(gfx::volumeGlow({-3,3,0},{3,3,0},light),0),"volume glow miss");
}
void drawing(){
    Surface s;draw::create(s,4,4,0);draw::fillRect(s,-1,-1,3,3,7);
    check(*draw::at(s,0,0)==7&&*draw::at(s,1,1)==7&&*draw::at(s,2,2)==0,"clipped fill");
    draw::frameRect(s,0,0,4,4,9);
    check(*draw::at(s,3,3)==9&&*draw::at(s,1,1)==7,"frame");
    Surface src;draw::create(src,2,2,0);*draw::at(src,1,1)=5;
    draw::blit(s,src,1,1,0);check(*draw::at(s,1,1)==7&&*draw::at(s,2,2)==5,"transparent blit");
    Rect r(-1,-1,3,3);r.clip(Rect(0,0,2,2));check(r==Rect(0,0,2,2)&&!r.contains(2,1),"rect bounds");
}
void palette(){
    Palette p;uint8_t vga[768]{};vga[3]=63;vga[4]=32;p.loadVga(vga);
    uint8_t r,g,b;p.getColor(1,r,g,b);check(r==255&&g==130&&b==0,"VGA expansion");
    p.setColor(2,20,30,40);check(p.findBestColor(20,30,40)==2,"nearest color");
    auto colors=p.colors();check(colors[2].r==20&&colors[2].g==30&&colors[2].b==40,"palette conversion");
}
void cursorTest(){
    uint8_t pixels[]={0,1};uint8_t pal[768]{};pal[3]=255;
    auto c=cursor::fromIndexed(pixels,2,1,2,pal,0,1,0);
    check(!c.empty()&&c.pixel(0,0)[3]==0&&c.pixel(1,0)[0]==255&&c.pixel(1,0)[3]==255,"cursor RGBA");
    auto big=cursor::scaled(c,2);check(big.w==4&&big.h==2&&big.hotX==2,"scaled hotspot");
    Surface s;s.create(3,2,PixelFormat::kRGBA32);cursor::draw(s,c,1,0);
    check(s.row(0)[4]==255&&s.row(0)[0]==0,"cursor hotspot draw");
}
void fontTest(){
    Surface s;s.create(24,16,PixelFormat::kRGBA32);
    check(font::drawText(s,0,0,"AB",{255,255,255})==12,"bitmap advance");
    check(std::any_of(s.pixels.begin(),s.pixels.end(),[](uint8_t x){return x!=0;}),"bitmap pixels");
    check(font::length("A\xc3\xa9")==2,"UTF-8 length");
}
void compute(){
    gfx::setComputeFactory({});std::string error;
    check(!gfx::createCompute(error)&&!error.empty(),"no backend");
    bool invoked=false;
    gfx::setComputeFactory([&](std::string &e)->std::unique_ptr<gfx::Compute>{invoked=true;e="fixture";return {};});
    check(!gfx::createCompute(error)&&invoked&&error=="fixture","factory dispatch");
    gfx::setComputeFactory({});
}
void rasterizer(){
    using namespace soft3d;
    Surface s;s.create(4,4,PixelFormat::kRGBA32);Rasterizer r;r.begin(s);
    ScreenVertex a{0,0,1,0,0},b{4,0,1,1,0},c{4,4,1,1,1},d{0,4,1,0,1};
    int hits=0;auto red=[&](float,float,uint8_t *p){++hits;p[0]=255;p[3]=255;return true;};
    r.drawTriangle(a,b,c,red);r.drawTriangle(a,c,d,red);
    check(hits==16,"top-left coverage");
    auto green=[](float,float,uint8_t *p){p[0]=0;p[1]=255;return true;};
    a.invZ=b.invZ=c.invZ=0.5f;r.drawTriangle(a,b,c,green);check(s.row(0)[0]==255,"far depth rejection");
    a.invZ=b.invZ=c.invZ=2;r.drawTriangle(a,b,c,green);check(s.row(0)[1]==255,"near depth acceptance");
}
void camera(){
    using namespace soft3d;
    OrbitCamera c({0,0,0},0,0,10,640,480);
    auto v=c.toView({0,0,0});auto p=c.project(v);
    check(near(v.z,10)&&near(p.x,320)&&near(p.y,240),"orbit centre");
    std::vector<ViewVertex> tri{{0,0,0,0,0},{1,0,2,1,0},{0,1,2,0,1}};
    auto clipped=clipNear(tri,1);
    check(clipped.size()==4&&std::all_of(clipped.begin(),clipped.end(),[](const auto &x){return x.z>=1;}),"near clipping");
}
void truetype(){
    ttf::Font f;check(!f.loaded(),"initial state");
    // Enough bytes for stb's signature inspection, but not a font.
    check(bool(f.load(std::vector<uint8_t>(64,0)))&&!f.loaded(),"invalid font signature");
}
}
int main(int argc,char **argv){
    try{
        if(argc!=2)return 2;std::string_view t=argv[1];
        if(t=="matrices")matrices();else if(t=="waves")waves();else if(t=="drawing")drawing();
        else if(t=="palette")palette();else if(t=="cursor")cursorTest();else if(t=="font")fontTest();
        else if(t=="compute")compute();else if(t=="rasterizer")rasterizer();else if(t=="camera")camera();
        else if(t=="truetype")truetype();else return 2;
        return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
