// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
using namespace retrogiva::assets;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
std::vector<uint8_t> bytes(std::string_view s){return {s.begin(),s.end()};}
void word(std::vector<uint8_t>& b,uint32_t n){for(int i=0;i<4;++i)b.push_back(uint8_t(n>>(8*i)));}
std::vector<uint8_t> glb(std::string_view json){
    auto j=bytes(json);while(j.size()%4)j.push_back(' ');
    std::vector<uint8_t> b;word(b,0x46546c67);word(b,2);word(b,uint32_t(20+j.size()));
    word(b,uint32_t(j.size()));word(b,0x4e4f534a);b.insert(b.end(),j.begin(),j.end());return b;
}
constexpr auto scene=R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"name":"Fixture"}]})";
void json(){GltfInfo i;std::string e;check(inspectGltf(bytes(scene),i,e)&&e.empty(),"JSON parse");
    check(i.format==GltfFormat::json&&i.scenes==1&&i.nodes==1&&i.meshes==0,"JSON metadata");}
void binary(){GltfInfo i;std::string e;check(inspectGltf(glb(scene),i,e),"GLB parse");
    check(i.format==GltfFormat::binary&&i.scenes==1&&i.nodes==1,"GLB metadata");}
void malformed(){GltfInfo i;std::string e;
    auto b=glb(scene);b.pop_back();check(!inspectGltf(b,i,e)&&!e.empty()&&i.format==GltfFormat::unknown,"truncated GLB");
    b=glb(scene);b[4]=1;check(!inspectGltf(b,i,e),"legacy GLB");
    b=glb(scene);b[12]=255;check(!inspectGltf(b,i,e),"invalid chunk length");
    check(!inspectGltf(bytes("{\"asset\": invalid }"),i,e),"bad JSON");
    check(!inspectGltf(bytes(R"({"asset":{"version":"1.0"}})"),i,e),"legacy JSON");
    check(!inspectGltf({},i,e),"empty input");
}
void external(){GltfInfo i;std::string e;
    auto b=bytes(R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":4,"uri":"missing.bin"}],"images":[{"uri":"missing.png"}]})");
    check(inspectGltf(b,i,e)&&i.buffers==1&&i.images==1,"metadata only, no external IO");
}
int main(int argc,char** argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="json")json();else if(t=="binary")binary();else if(t=="malformed")malformed();else if(t=="external")external();else return 2;
    return 0;}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
