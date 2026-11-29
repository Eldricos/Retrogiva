// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include <bit>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace retrogiva::assets;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
void word(std::vector<uint8_t>& b,uint32_t v,size_t n=4){for(size_t i=0;i<n;++i)b.push_back(uint8_t(v>>(8*i)));}
void f(std::vector<uint8_t>& b,float v){word(b,std::bit_cast<uint32_t>(v));}
std::vector<uint8_t> glb(std::string j,std::vector<uint8_t> bin){
    while(j.size()%4)j+=' ';while(bin.size()%4)bin.push_back(0);
    std::vector<uint8_t> b;word(b,0x46546c67);word(b,2);word(b,uint32_t(28+j.size()+bin.size()));
    word(b,uint32_t(j.size()));word(b,0x4e4f534a);b.insert(b.end(),j.begin(),j.end());
    word(b,uint32_t(bin.size()));word(b,0x004e4942);b.insert(b.end(),bin.begin(),bin.end());return b;
}
struct Fixture {std::string json;std::vector<uint8_t> bin;};
Fixture fixture(int indexBytes=2,bool indexed=true,bool multi=false){
    Fixture x;
    // Interleaved float POSITION/NORMAL, normalized ushort UV, ubyte RGBA.
    for(int i=0;i<3;++i){
        f(x.bin,i==1?2.f:-1.f);f(x.bin,i==2?3.f:0.f);f(x.bin,-2.f);
        f(x.bin,0);f(x.bin,0);f(x.bin,1);
        word(x.bin,i==1?65535:0,2);word(x.bin,i==2?65535:0,2);
        word(x.bin,0xff8040ff);
    }
    for(int i:{2,0,1})word(x.bin,uint32_t(i),size_t(indexBytes));
    const int type=indexBytes==1?5121:indexBytes==2?5123:5125;
    std::string p=R"({"attributes":{"POSITION":0,"NORMAL":1,"TEXCOORD_0":2,"COLOR_0":3},"material":0)";
    if(indexed)p+=",\"indices\":4";p+="}";
    x.json=R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":)"+std::to_string(x.bin.size())+
        R"(}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":96,"byteStride":32},{"buffer":0,"byteOffset":96,"byteLength":)"+std::to_string(indexBytes*3)+
        R"(}],"accessors":[{"bufferView":0,"byteOffset":0,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":0,"byteOffset":12,"componentType":5126,"count":3,"type":"VEC3"},{"bufferView":0,"byteOffset":24,"componentType":5123,"normalized":true,"count":3,"type":"VEC2"},{"bufferView":0,"byteOffset":28,"componentType":5121,"normalized":true,"count":3,"type":"VEC4"},{"bufferView":1,"componentType":)"+std::to_string(type)+
        R"(,"count":3,"type":"SCALAR"}],"materials":[{}],"meshes":[{"name":"Fixture","primitives":[)"+p+(multi?","+p:"")+"]}]}";
    return x;
}
void replace(std::string &s,std::string_view a,std::string_view b){auto i=s.find(a);check(i!=std::string::npos,"fixture edit");s.replace(i,a.size(),b);}
StaticGeometry load(const Fixture &f){StaticGeometry g;std::string e;if(!importStaticGlb(glb(f.json,f.bin),g,e))throw std::runtime_error(e);return g;}
void indexed(){
    for(int n:{1,2,4}){
        auto g=load(fixture(n));auto &p=g.meshes.at(0).primitives.at(0);
        check(g.meshes[0].name=="Fixture"&&p.material==0,"mesh/material");
        check(p.vertices.size()==3&&p.indices==std::vector<uint32_t>{2,0,1},"index conversion");
        check(p.minimum[0]==-1&&p.minimum[2]==-2&&p.maximum[0]==2&&p.maximum[1]==3,"bounds");
        auto &v=p.vertices[1];check(v.pos[0]==2&&v.normal[2]==1&&v.uv[0]==1&&v.uv[1]==0,"attributes");
        check(v.color[0]==255&&v.color[1]==64&&v.color[2]==128&&v.color[3]==255,"normalized color");
    }
}
void sequential(){auto g=load(fixture(2,false,true));check(g.meshes[0].primitives.size()==2,"multiple primitives");
    for(auto &p:g.meshes[0].primitives)check(p.indices==std::vector<uint32_t>{0,1,2},"sequential indices");}
void defaults(){auto f=fixture();replace(f.json,R"(,"NORMAL":1,"TEXCOORD_0":2,"COLOR_0":3)","");auto g=load(f);
    auto &v=g.meshes[0].primitives[0].vertices[0];check(v.normal[1]==1&&v.uv[0]==0&&v.uv2[0]==0&&v.color[0]==255&&v.color[3]==255,"defaults");}
void reject(const Fixture &f){StaticGeometry g;g.meshes.resize(1);std::string e;
    check(!importStaticGlb(glb(f.json,f.bin),g,e)&&g.meshes.empty()&&!e.empty(),"expected rejection");}
void bounds(){
    auto f=fixture();f.bin[96]=3;reject(f);
    f=fixture();replace(f.json,"\"byteLength\":96","\"byteLength\":95");reject(f);
    f=fixture();replace(f.json,"\"count\":3","\"count\":4294967295");reject(f);
    f=fixture();f.bin[0]=0;f.bin[1]=0;f.bin[2]=128;f.bin[3]=127;reject(f);
    f=fixture();replace(f.json,"\"byteOffset\":0,\"componentType\"","\"byteOffset\":4294967295,\"componentType\"");reject(f);
}
void unsupported(){
    auto f=fixture();replace(f.json,"\"asset\":","\"extensionsRequired\":[\"KHR_draco_mesh_compression\"],\"asset\":");reject(f);
    f=fixture();replace(f.json,"\"attributes\":","\"mode\":1,\"attributes\":");reject(f);
    f=fixture();replace(f.json,"\"byteLength\":102","\"uri\":\"external.bin\",\"byteLength\":102");reject(f);
    f=fixture();replace(f.json,"\"count\":3,\"type\":\"SCALAR\"","\"count\":2,\"type\":\"SCALAR\"");reject(f);
}
int main(int argc,char**argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="indexed")indexed();else if(t=="sequential")sequential();else if(t=="defaults")defaults();else if(t=="bounds")bounds();else if(t=="unsupported")unsupported();else return 2;
    return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
