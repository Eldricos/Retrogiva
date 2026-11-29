// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include <bit>
#include <iostream>
#include <stdexcept>
using namespace retrogiva::assets;
void check(bool ok,const char *m){if(!ok)throw std::runtime_error(m);}
void word(std::vector<uint8_t>& b,uint32_t n){for(int i=0;i<4;++i)b.push_back(uint8_t(n>>(8*i)));}
std::vector<uint8_t> fixture(std::string nodes,std::string scenes=""){
    std::string j=R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":36}],"bufferViews":[{"buffer":0,"byteLength":36}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],"nodes":)"+nodes+scenes+"}";
    while(j.size()%4)j+=' ';
    std::vector<uint8_t>b;word(b,0x46546c67);word(b,2);word(b,uint32_t(28+j.size()+36));word(b,uint32_t(j.size()));word(b,0x4e4f534a);b.insert(b.end(),j.begin(),j.end());word(b,36);word(b,0x004e4942);
    for(float v:{0.f,0.f,0.f,1.f,0.f,0.f,0.f,1.f,0.f})word(b,std::bit_cast<uint32_t>(v));return b;
}
ObjectMetadata parse(std::string_view j){ObjectMetadata m;std::string e;if(!parseObjectMetadata(j,m,e))throw std::runtime_error(e);return m;}
void kinds(){
    using K=ObjectKind;
    for(auto [name,k]:std::initializer_list<std::pair<const char*,K>>{{"render",K::render},{"room",K::room},{"portal",K::portal},{"collision",K::collision},{"player_spawn",K::player_spawn},{"enemy_spawn",K::enemy_spawn},{"door",K::door},{"keycard_reader",K::keycard_reader},{"trigger",K::trigger},{"pickup",K::pickup},{"navigation",K::navigation},{"audio_emitter",K::audio_emitter}}){
        std::string j=std::string(R"({"rg_version":1,"rg_kind":")")+name+R"(","rg_id":"obj")";
        if(k==K::portal)j+=R"(,"rg_room":"a","rg_room_to":"b")";
        if(k==K::keycard_reader)j+=R"(,"rg_target":"door","rg_key":"red")";
        if(k==K::enemy_spawn||k==K::pickup||k==K::audio_emitter)j+=R"(,"rg_resource":"fixture")";
        auto m=parse(j+"}");check(m.kind==k&&m.version==1&&m.id=="obj","kind");
    }
    auto m=parse(R"({"nested":{"rg_kind":"ignored","a":[1,true,null]},"label":"test"})");check(m.version==0&&m.visible,"unrelated extras");
    m=parse(R"({"rg_version":1,"rg_kind":"collision","rg_id":"\u0063ollider","rg_visible":1})");check(m.id=="collider"&&m.visible,"escaped ID and integer boolean");
    check(!parse(R"({"rg_version":1,"rg_kind":"collision","rg_id":"c"})").visible,"hidden default");
}
void invalid(){
    for(auto j:{R"({"rg_kind":"door"})",R"({"rg_version":2,"rg_id":"x","rg_kind":"door"})",R"({"rg_version":1,"rg_id":"x","rg_kind":"unknown"})",R"({"rg_version":1,"rg_id":"bad id","rg_kind":"door"})",R"({"rg_version":1,"rg_id":"x","rg_kind":"door","rg_id":"y"})",R"({"rg_version":1,"rg_id":"x","rg_kind":"portal","rg_room":"a","rg_room_to":"a"})",R"({"rg_version":1,"rg_id":"x","rg_kind":"keycard_reader"})",R"({"rg_version":1,"rg_id":"x","rg_kind":"audio_emitter"})",R"({"rg_version":1,"rg_id":"x","rg_kind":"render","rg_typo":1})",R"({"rg_version":1.0,"rg_id":"x","rg_kind":"render"})"}){
        ObjectMetadata m;m.version=1;std::string e;check(!parseObjectMetadata(j,m,e)&&m.version==0&&!e.empty(),"invalid property rejected");
    }
}
void references(){
    auto b=fixture(R"([{"mesh":0,"extras":{"rg_version":1,"rg_id":"a","rg_kind":"room"}},{"mesh":0,"extras":{"rg_version":1,"rg_id":"b","rg_kind":"room"}},{"mesh":0,"extras":{"rg_version":1,"rg_id":"p","rg_kind":"portal","rg_room":"a","rg_room_to":"b"}},{"mesh":0,"extras":{"rg_version":1,"rg_id":"d","rg_kind":"door","rg_key":"red"}},{"extras":{"rg_version":1,"rg_id":"r","rg_kind":"keycard_reader","rg_target":"d","rg_key":"red"}},{"extras":{"rg_version":1,"rg_id":"spawn","rg_kind":"player_spawn","rg_room":"a"},"translation":[1,2,3]},{"mesh":0}])");
    StaticScene s;std::string e;if(!importStaticScene(b,s,e))throw std::runtime_error(e);
    check(s.objects.size()==6&&s.instances.size()==5&&s.renderInstances==std::vector<size_t>{3,6},"visible instances");
    check(s.nodes[2].metadata.roomNode==0&&s.nodes[2].metadata.roomToNode==1&&s.nodes[4].metadata.targetNode==3&&s.nodes[5].metadata.roomNode==0,"resolved references");
    check(s.nodes[5].world[12]==1&&s.nodes[5].world[13]==2&&s.nodes[5].world[14]==3,"spawn transform");
}
void rejected(){
    for(auto nodes:{
        R"([{"mesh":0,"extras":{"rg_version":1,"rg_id":"a","rg_kind":"room"}},{"mesh":0,"extras":{"rg_version":1,"rg_id":"a","rg_kind":"room"}}])",
        R"([{"extras":{"rg_version":1,"rg_id":"a","rg_kind":"room"}}])",
        R"([{"extras":{"rg_version":1,"rg_id":"a","rg_kind":"player_spawn","rg_room":"missing"}}])",
        R"([{"mesh":0,"extras":{"rg_version":1,"rg_id":"a","rg_kind":"render"}},{"extras":{"rg_version":1,"rg_id":"b","rg_kind":"keycard_reader","rg_target":"a","rg_key":"red"}}])",
        R"([{"mesh":0,"extras":{"rg_version":1,"rg_id":"a","rg_kind":"door","rg_key":"blue"}},{"extras":{"rg_version":1,"rg_id":"b","rg_kind":"keycard_reader","rg_target":"a","rg_key":"red"}}])"
    }){
        StaticScene s;s.nodes.resize(1);std::string e;check(!importStaticScene(fixture(nodes),s,e)&&s.nodes.empty()&&!e.empty(),"invalid scene metadata");
    }
}
void selection(){
    auto b=fixture(R"([{"mesh":0,"extras":{"rg_version":1,"rg_id":"a","rg_kind":"room"}},{"extras":{"rg_version":1,"rg_id":"spawn","rg_kind":"player_spawn","rg_room":"a"}}])",R"(,"scenes":[{"nodes":[0]},{"nodes":[1]}])");
    StaticScene s;std::string e;check(importStaticScene(b,s,e,0)&&s.objects.size()==1&&s.renderInstances.empty(),"selected scene");
    check(!importStaticScene(b,s,e,1)&&s.nodes.empty(),"inactive target rejected");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="kinds")kinds();else if(t=="invalid")invalid();else if(t=="references")references();else if(t=="rejected")rejected();else if(t=="selection")selection();else return 2;
    return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
