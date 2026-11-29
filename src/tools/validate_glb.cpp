// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/indoor_world.h"
#include <filesystem>
#include <fstream>
#include <iostream>
int main(int argc,char **argv){
    if(argc!=3||(std::string_view(argv[1])!="--validate-glb"&&std::string_view(argv[1])!="--inspect-world")){
        std::cerr<<"Usage: retrogiva-tool [--validate-glb|--inspect-world] file.glb\n";return 2;
    }
    std::ifstream in(std::filesystem::path(argv[2]),std::ios::binary|std::ios::ate);
    if(!in){std::cerr<<"Cannot open asset\n";return 1;}
    auto size=in.tellg();
    if(size<=0||size>64*1024*1024){std::cerr<<"Invalid asset size\n";return 1;}
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    in.seekg(0);if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()))){std::cerr<<"Read failed\n";return 1;}
    retrogiva::assets::StaticAsset asset;std::string error;
    if(!retrogiva::assets::importStaticAsset(bytes,asset,error)){std::cerr<<error<<'\n';return 1;}
    if(std::string_view(argv[1])=="--inspect-world"){
        retrogiva::world::IndoorWorld world;
        if(!retrogiva::world::build(asset.scene,world,error)){std::cerr<<error<<'\n';return 1;}
        std::cout<<"WORLD PASS rooms="<<world.rooms.size()<<" portals="<<world.portalNodes.size()
                 <<" unassignedObjects="<<world.unassignedObjects.size()<<" unassignedRender="<<world.unassignedRenderNodes.size()<<'\n';
        for(const auto &r:world.rooms)std::cout<<"ROOM "<<r.id<<" id="<<r.name<<" node="<<r.node<<" objects="<<r.objects.size()<<" render="<<r.renderNodes.size()<<'\n';
        return 0;
    }
    for(const auto &w:asset.surfaces.warnings)std::cout<<"WARNING "<<w<<'\n';
    std::cout<<"GLB PASS meshes="<<asset.scene.geometry.meshes.size()<<" nodes="<<asset.scene.nodes.size()
             <<" objects="<<asset.scene.objects.size()<<" visible="<<asset.scene.renderInstances.size()
             <<" materials="<<asset.surfaces.materials.size()<<" images="<<asset.surfaces.images.size()<<'\n';
    return 0;
}
