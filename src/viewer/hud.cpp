// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/hud.h"
#include "graphics/font.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::hud {
namespace {
using reluva::Color;
constexpr Color brass{180,145,84},ink{22,29,29},light{231,225,207},muted{155,168,158},green{119,182,134},red{220,94,76},cyan{112,211,211},amber{241,183,92};
struct Canvas {
    reluva::Surface& s;
    int scale;
    void rect(int x,int y,int w,int h,Color c,uint8_t a=255){
        int x0=std::clamp(x,0,s.w),x1=std::clamp(x+w,0,s.w),y0=std::clamp(y,0,s.h),y1=std::clamp(y+h,0,s.h);
        for(int j=y0;j<y1;++j){auto* p=s.row(j)+x0*4;for(int i=x0;i<x1;++i,p+=4){p[0]=c.r;p[1]=c.g;p[2]=c.b;p[3]=a;}}
    }
    void panel(int x,int y,int w,int h){
        rect(x,y,w,h,brass);rect(x+scale,y+scale,w-2*scale,h-2*scale,ink,238);
        rect(x+3*scale,y+3*scale,3*scale,3*scale,brass);
        rect(x+w-6*scale,y+3*scale,3*scale,3*scale,brass);
        rect(x+3*scale,y+h-6*scale,3*scale,3*scale,brass);
        rect(x+w-6*scale,y+h-6*scale,3*scale,3*scale,brass);
    }
    void text(int x,int y,int w,std::string value,Color c,int n=1,bool center=false){
        int font=scale*n,limit=std::max(0,w/(reluva::font::kAdvance*font));
        // Metadata names are sanitized to one ASCII line; font has no wrapping.
        for(auto& ch:value)if(static_cast<unsigned char>(ch)<32||static_cast<unsigned char>(ch)>126)ch='?';
        if(int(value.size())>limit){value.resize(size_t(limit));if(limit>=3)value.replace(value.size()-3,3,"...");}
        if(center)x+=(w-int(value.size())*reluva::font::kAdvance*font)/2;
        reluva::font::drawText(s,x,y,value,c,font);
    }
    void meter(int x,int y,int w,int h,double fraction,Color c){
        rect(x,y,w,h,Color{55,64,60});
        rect(x,y,int(std::lround(w*std::clamp(fraction,0.,1.))),h,c);
    }
};
}
bool draw(reluva::Surface& s,const State& v){
    if(s.format!=reluva::PixelFormat::kRGBA32||s.w<320||s.h<240||s.w>4096||s.h>4096||s.pitch<s.w*4||s.pixels.size()<size_t(s.pitch)*s.h)return false;
    if(v.maxHp<=0||v.hp<0||v.hp>v.maxHp||v.capacity<=0||v.loaded<0||v.loaded>v.capacity||v.reserve<0||
        !std::isfinite(v.reloadLeft)||!std::isfinite(v.reloadSeconds)||v.reloadSeconds<=0||v.reloadLeft<0||!std::isfinite(v.damageFlash))return false;
    Canvas c{s,std::max(1,std::min(s.w/640,s.h/480))};
    int u=c.scale,margin=8*u,w=s.w-margin*2;
    if(v.damageFlash>0&&!v.dead){
        auto a=uint8_t(std::lround(135*std::clamp(v.damageFlash,0.,1.)));
        int edge=5*u;c.rect(0,0,s.w,edge,red,a);c.rect(0,s.h-edge,s.w,edge,red,a);
        c.rect(0,edge,edge,s.h-2*edge,red,a);c.rect(s.w-edge,edge,edge,s.h-2*edge,red,a);
    }
    int top=margin,topH=36*u;
    c.panel(margin,top,w,topH);
    c.text(margin+10*u,top+6*u,w-20*u,"OBJECTIVE",brass);
    c.text(margin+10*u,top+19*u,w-20*u,v.objective.empty()?"EXPLORE THE FACILITY":v.objective,light);
    int roomY=top+topH+4*u;
    c.rect(margin,roomY,w,11*u,ink,215);
    c.text(margin+3*u,roomY+2*u,w-6*u,"SECTOR: "+(v.room.empty()?std::string("UNKNOWN"):v.room),light);
    int bottom=s.h-margin-62*u;
    c.panel(margin,bottom,w,62*u);
    int leftW=w*35/100,rightW=w*35/100,middleW=w-leftW-rightW;
    int mid=margin+leftW,right=mid+middleW;
    c.rect(mid,bottom+7*u,u,48*u,brass);c.rect(right,bottom+7*u,u,48*u,brass);
    auto hpColor=v.hp*4<=v.maxHp?red:green;
    c.text(margin+9*u,bottom+7*u,leftW-18*u,"VITALITY",brass);
    c.text(margin+9*u,bottom+21*u,leftW-18*u,std::to_string(v.hp)+"/"+std::to_string(v.maxHp),hpColor,2);
    c.meter(margin+9*u,bottom+37*u,leftW-18*u,8*u,double(v.hp)/v.maxHp,hpColor);
    c.text(mid+7*u,bottom+7*u,middleW-14*u,"ACCESS KEYS",brass);
    int cardX=mid+8*u,cardY=bottom+23*u;
    size_t count=std::min(v.keys.size(),size_t(std::max(0,(middleW-16*u)/(19*u))));
    for(size_t i=0;i<count;++i){
        int x=cardX+int(i)*19*u;
        Color key=v.keys[i]=="red"?red:v.keys[i]=="blue"?cyan:v.keys[i]=="green"?green:brass;
        c.rect(x,cardY,15*u,10*u,key);c.rect(x+2*u,cardY+2*u,10*u,u,ink);c.rect(x+2*u,cardY+5*u,7*u,u,ink);
    }
    c.text(mid+7*u,bottom+39*u,middleW-14*u,v.keys.empty()?"NONE":std::to_string(v.keys.size())+" HELD",muted);
    c.text(right+9*u,bottom+7*u,rightW-18*u,"PULSE",brass);
    c.text(right+9*u,bottom+21*u,rightW-18*u,std::to_string(v.loaded)+" / "+std::to_string(v.reserve),v.loaded?cyan:red,2);
    if(v.reloadLeft>0&&!v.dead){
        c.meter(right+9*u,bottom+36*u,rightW-18*u,6*u,1-v.reloadLeft/v.reloadSeconds,amber);
        c.text(right+9*u,bottom+45*u,rightW-18*u,"RELOADING",amber);
    }else{
        int slots=std::min(v.capacity,12),width=(rightW-18*u)/slots;
        for(int i=0;i<slots;++i)c.rect(right+9*u+i*width,bottom+36*u,std::max(1,width-2*u),9*u,
            i<v.loaded?cyan:Color{55,64,60});
        c.text(right+9*u,bottom+46*u,rightW-18*u,v.loaded?"F RELOAD":"EMPTY - F",muted);
    }
    if(v.muted||v.audioUnavailable)c.text(margin,roomY+13*u,w,v.audioUnavailable?"AUDIO UNAVAILABLE":"AUDIO MUTED",amber);
    if(v.dead||v.complete){
        int boxW=std::min(w,280*u),x=(s.w-boxW)/2,y=s.h/2-26*u;
        c.panel(x,y,boxW,52*u);
        c.text(x+6*u,y+8*u,boxW-12*u,v.dead?"SIGNAL LOST":"MISSION COMPLETE",v.dead?red:green,1,true);
        c.text(x+6*u,y+28*u,boxW-12*u,"R RESTART | F9 LOAD",light,1,true);
        return true;
    }
    if(v.aim!=Aim::none){
        int x=s.w/2,y=s.h/2;
        Color col=v.aim==Aim::target?green:v.aim==Aim::world?amber:light;
        for(int k=3;k<=8;++k){
            c.rect(x-k*u,y-u,u,3*u,ink);c.rect(x+k*u,y-u,u,3*u,ink);
            c.rect(x-u,y-k*u,3*u,u,ink);c.rect(x-u,y+k*u,3*u,u,ink);
        }
        for(int k=3;k<=7;++k){c.rect(x-k*u,y,u,u,col);c.rect(x+k*u,y,u,u,col);c.rect(x,y-k*u,u,u,col);c.rect(x,y+k*u,u,u,col);}
        c.rect(x,y,u,u,col);
    }
    if(!v.prompt.empty()){
        int boxW=std::min(w,360*u),x=(s.w-boxW)/2,y=bottom-31*u;
        c.panel(x,y,boxW,23*u);c.text(x+6*u,y+7*u,boxW-12*u,v.prompt,light,1,true);
    }
    if(!v.feedback.empty())c.text(margin,bottom-45*u,w,v.feedback,amber,1,true);
    return true;
}
bool validate(std::string& error){
    auto fail=[&](const char* e){error=e;return false;};
    for(auto dims: {std::pair{320,240},std::pair{640,480},std::pair{800,600},std::pair{1280,720},std::pair{1920,1080}}){
        reluva::Surface s;s.create(dims.first,dims.second,reluva::PixelFormat::kRGBA32);
        State v;v.objective=std::string(300,'X');v.prompt="E OPEN GATE";v.keys={"red","blue","green"};v.aim=Aim::target;
        if(!draw(s,v))return fail("HUD layout");
        auto baseline=s.pixels;auto center=size_t(s.h/2)*s.pitch+size_t(s.w/2)*4;
        if(s.pixels[center+3]!=255||s.pixels[center+1]!=green.g)return fail("Reticle");
        if(s.pixels[(size_t(s.h/2)*s.pitch)+3]!=0)return fail("Transparent scene area");
        std::fill(s.pixels.begin(),s.pixels.end(),0);v.hp=20;v.loaded=0;v.reloadLeft=.6;v.damageFlash=1;
        if(!draw(s,v)||s.pixels==baseline||s.pixels[3]!=135)return fail("Damage/reload");
        std::fill(s.pixels.begin(),s.pixels.end(),0);v.dead=true;v.hp=0;
        if(!draw(s,v)||s.pixels[center+3]!=238)return fail("Defeat panel");
        auto defeat=s.pixels;std::fill(s.pixels.begin(),s.pixels.end(),0);v.dead=false;v.complete=true;
        if(!draw(s,v)||s.pixels==defeat)return fail("Completion panel");
        v.hp=-1;if(draw(s,v))return fail("Invalid health");
    }
    return true;
}
}
