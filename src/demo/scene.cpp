// SPDX-License-Identifier: GPL-3.0-or-later
#include "demo/scene.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::demo {
using namespace reluva::gfx;
namespace {
void quad(Mesh &m,Vec3 a,Vec3 b,Vec3 c,Vec3 d,Vec3 n,float repeat,uint8_t shade){
    const uint32_t base=static_cast<uint32_t>(m.vertices.size());
    const Vec3 p[]={a,b,c,d};const float uv[4][2]={{0,repeat},{repeat,repeat},{repeat,0},{0,0}};
    for(int i=0;i<4;++i){Vertex v{};std::copy(p[i].begin(),p[i].end(),v.pos);
        std::copy(n.begin(),n.end(),v.normal);v.uv[0]=uv[i][0];v.uv[1]=uv[i][1];
        v.color[0]=v.color[1]=v.color[2]=shade;v.color[3]=255;m.vertices.push_back(v);}
    for(uint32_t i:{0u,1u,2u,0u,2u,3u})m.indices.push_back(base+i);
}
}
Mesh room(){
    Mesh m;
    quad(m,{-6,0,6},{6,0,6},{6,0,-6},{-6,0,-6},{0,1,0},6,210);
    quad(m,{-6,4,-6},{6,4,-6},{6,4,6},{-6,4,6},{0,-1,0},6,105);
    quad(m,{-6,0,-6},{6,0,-6},{6,4,-6},{-6,4,-6},{0,0,1},4,180);
    quad(m,{6,0,6},{-6,0,6},{-6,4,6},{6,4,6},{0,0,-1},4,180);
    quad(m,{-6,0,6},{-6,0,-6},{-6,4,-6},{-6,4,6},{1,0,0},4,145);
    quad(m,{6,0,-6},{6,0,6},{6,4,6},{6,4,-6},{-1,0,0},4,160);
    return m;
}
Mesh cube(){
    Mesh m;
    quad(m,{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1},{0,0,1},1,255);
    quad(m,{1,-1,-1},{-1,-1,-1},{-1,1,-1},{1,1,-1},{0,0,-1},1,155);
    quad(m,{-1,-1,-1},{-1,-1,1},{-1,1,1},{-1,1,-1},{-1,0,0},1,195);
    quad(m,{1,-1,1},{1,-1,-1},{1,1,-1},{1,1,1},{1,0,0},1,220);
    quad(m,{-1,1,1},{1,1,1},{1,1,-1},{-1,1,-1},{0,1,0},1,240);
    quad(m,{-1,-1,-1},{1,-1,-1},{1,-1,1},{-1,-1,1},{0,-1,0},1,130);
    return m;
}
std::vector<uint8_t> texture(bool brass){
    std::vector<uint8_t> p(64*64*4);
    for(int y=0;y<64;++y)for(int x=0;x<64;++x){
        int a=x%32,b=y%32;
        bool seam=a<2||b<2||a>29||b>29;
        bool rivet=(a>=4&&a<=6||a>=25&&a<=27)&&(b>=4&&b<=6||b>=25&&b<=27);
        int noise=(x*17+y*31+x*y*3)%13-6;
        int base=seam?45:rivet?205:((x/32+y/32)%2?135:115);
        auto i=size_t(y*64+x)*4;
        p[i]=uint8_t(std::clamp(base+noise+(brass?40:0),0,255));
        p[i+1]=uint8_t(std::clamp(base+noise+(brass?12:0),0,255));
        p[i+2]=uint8_t(std::clamp(base+noise+(brass?-45:8),0,255));p[i+3]=255;
    }return p;
}
Mesh diagnosticMesh(){
    Mesh m;
    quad(m,{-2.3f,.8f,0},{-.25f,.8f,0},{-.25f,2.5f,0},{-2.3f,2.5f,0},{0,0,1},1,255);
    quad(m,{.25f,.8f,0},{2.3f,.8f,0},{2.3f,2.5f,0},{.25f,2.5f,0},{0,0,1},1,255);
    quad(m,{-2.3f,.1f,3},{2.3f,.1f,3},{2.3f,.1f,-5},{-2.3f,.1f,-5},{0,1,0},12,255);
    quad(m,{.65f,2.65f,-1},{-.65f,2.65f,-1},{-.65f,3.25f,-1},{.65f,3.25f,-1},{0,0,-1},1,255);
    return m;
}
std::vector<uint8_t> diagnosticTexture(bool checker){
    std::vector<uint8_t> p(256*256*4);
    for(int y=0;y<256;++y)for(int x=0;x<256;++x){
        auto i=size_t(y*256+x)*4;
        int value=((x/2+y/2)%2)?255:0;
        p[i]=uint8_t(checker?value:x);
        p[i+1]=uint8_t(checker?value:y);
        p[i+2]=uint8_t(checker?value:((x+y)/2));
        p[i+3]=255;
    }
    return p;
}
void Camera::turn(float dx,float dy){
    yaw=std::remainder(yaw+dx,6.28318530718f);
    pitch=std::clamp(pitch+dy,-1.45f,1.45f);
}
void Camera::move(float forward,float sideways,float seconds){
    float len=std::sqrt(forward*forward+sideways*sideways);
    if(len>1){forward/=len;sideways/=len;}
    float step=3*std::clamp(seconds,0.f,0.1f);
    eye[0]=std::clamp(eye[0]+step*(std::sin(yaw)*forward+std::cos(yaw)*sideways),-5.5f,5.5f);
    eye[2]=std::clamp(eye[2]+step*(-std::cos(yaw)*forward+std::sin(yaw)*sideways),-5.5f,5.5f);
}
Mat4 Camera::viewProjection(float aspect)const{
    Vec3 f{std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)};
    return multiply(perspective(1.0471975512f,aspect,0.1f,40.f),lookAlong(eye,f,{0,1,0}));
}
Mat4 cubeModel(float seconds){
    auto m=identity();float a=seconds*0.7f,c=std::cos(a),s=std::sin(a);
    m[0]=c;m[2]=-s;m[8]=s;m[10]=c;m[13]=1.4f;return m;
}
reluva::audio::Sound tone(){
    reluva::audio::Sound s;s.rate=22050;s.channels=1;s.format=1;s.samples.resize(22050);
    for(size_t i=0;i<s.samples.size();++i){
        float t=float(i)/s.rate;float env=std::min({1.f,t/0.02f,std::max(0.f,(1.f-t)/0.05f)});
        s.samples[i]=int16_t(9000*env*std::sin(6.28318530718f*440*t));
    }return s;
}
}
