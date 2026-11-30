// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/skinned_glb.h"
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace retrogiva::assets;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
void word(std::vector<uint8_t>& b,uint32_t v){for(int i=0;i<4;++i)b.push_back(uint8_t(v>>(8*i)));}
void f(std::vector<uint8_t>& b,float v){word(b,std::bit_cast<uint32_t>(v));}
struct Fixture{std::string j;std::vector<uint8_t> b;};
Fixture fixture(){
    Fixture x;
    for(float v:{0.f,0.f,0.f,1.f,0.f,0.f,0.f,1.f,0.f})f(x.b,v);
    for(int i=0;i<3;++i){x.b.insert(x.b.end(),{0,1,0,0});}
    for(int i=0;i<3;++i){x.b.insert(x.b.end(),{128,127,0,0});}
    for(int j=0;j<2;++j)for(int k=0;k<16;++k)f(x.b,k%5==0?1.f:0.f);
    x.j=R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":188}],"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":12},{"buffer":0,"byteOffset":48,"byteLength":12},{"buffer":0,"byteOffset":60,"byteLength":128}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":1,"componentType":5121,"count":3,"type":"VEC4"},{"bufferView":2,"componentType":5121,"normalized":true,"count":3,"type":"VEC4"},{"bufferView":3,"componentType":5126,"count":2,"type":"MAT4"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"JOINTS_0":1,"WEIGHTS_0":2}}]}],"nodes":[{"name":"Mesh","mesh":0,"skin":0},{"name":"Root","children":[2]},{"name":"Helper","children":[3]},{"name":"Tip","translation":[0,1,0]}],"skins":[{"joints":[3,1],"skeleton":1,"inverseBindMatrices":3}],"scenes":[{"nodes":[0,1]}],"scene":0})";
    return x;
}
std::vector<uint8_t> glb(Fixture x){
    while(x.j.size()%4)x.j+=' ';while(x.b.size()%4)x.b.push_back(0);
    std::vector<uint8_t> b;word(b,0x46546c67);word(b,2);word(b,uint32_t(28+x.j.size()+x.b.size()));
    word(b,uint32_t(x.j.size()));word(b,0x4e4f534a);b.insert(b.end(),x.j.begin(),x.j.end());
    word(b,uint32_t(x.b.size()));word(b,0x004e4942);b.insert(b.end(),x.b.begin(),x.b.end());return b;
}
void edit(Fixture& x,std::string_view a,std::string_view b){auto i=x.j.find(a);check(i!=std::string::npos,"fixture edit");x.j.replace(i,a.size(),b);}
int main(){try{
    auto x=fixture();SkinnedAsset a;std::string e;
    if(!importSkinnedGlb(glb(x),a,e))throw std::runtime_error(e);
    check(a.nodes.size()==4&&a.nodes[3].parent==2&&a.nodes[3].translation[1]==1,"hierarchy");
    check(a.skins[0].joints==std::vector<size_t>{3,1}&&a.skins[0].inverseBind[1][15]==1,"palette order");
    check(a.parentFirst.size()==4&&a.influences[0][0].size()==3,"geometry");
    auto v=a.influences[0][0][0];check(v.joints[1]==1&&std::abs(v.weights[0]-128.f/255)<1e-6,"weights");
    StaticGeometry g;check(!importStaticGlb(glb(x),g,e),"static rejects skin");
    edit(x,",\"inverseBindMatrices\":3","");check(importSkinnedGlb(glb(x),a,e)&&a.skins[0].inverseBind[0][0]==1,"identity default");
    auto reject=[&](Fixture y){check(!importSkinnedGlb(glb(y),a,e)&&a.nodes.empty()&&!e.empty(),"transactional rejection");};
    x=fixture();x.b[36]=2;reject(x);
    x=fixture();x.b[48]=x.b[49]=0;reject(x);
    x=fixture();edit(x,"\"joints\":[3,1]","\"joints\":[3,3]");reject(x);
    x=fixture();edit(x,"\"skeleton\":1","\"skeleton\":0");reject(x);
    x=fixture();edit(x,"\"WEIGHTS_0\":2","\"WEIGHTS_1\":2");reject(x);
    x=fixture();x.b[62]=128;x.b[63]=127;reject(x);
    x=fixture();edit(x,"\"byteLength\":128","\"byteLength\":127");reject(x);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
