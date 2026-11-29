// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/indoor_world.h"
#include <cmath>
namespace retrogiva::world {
const Room *IndoorWorld::find(RoomId id)const{return id&&size_t(id)<=rooms.size()?&rooms[id-1]:nullptr;}
RoomId IndoorWorld::find(std::string_view name)const{auto i=roomIds.find(name);return i==roomIds.end()?noRoom:i->second;}
bool build(const assets::StaticScene &s,IndoorWorld &out,std::string &error){
    out={};error.clear();IndoorWorld w;
    auto fail=[&](size_t k,const char *message){error="Node "+std::to_string(k)+": "+message;return false;};
    if(s.nodes.size()>65536){error="World node budget exceeded";return false;}
    w.nodeRooms.resize(s.nodes.size(),noRoom);
    std::vector<bool> objects(s.nodes.size(),false),visible(s.nodes.size(),false);
    // Source node order makes dense IDs independent of traversal/root order.
    for(size_t k:s.objects){
        if(k>=s.nodes.size()||objects[k])return fail(k,"Invalid or repeated object node");
        const auto &n=s.nodes[k];
        if(!n.active||n.metadata.version!=1)return fail(k,"Invalid active object metadata");
        objects[k]=true;
    }
    for(size_t k:s.renderInstances){
        if(k>=s.nodes.size()||visible[k])return fail(k,"Invalid or repeated render node");
        const auto &n=s.nodes[k];
        if(!n.active||!n.metadata.visible||n.mesh<0||size_t(n.mesh)>=s.geometry.meshes.size())return fail(k,"Invalid visible mesh node");
        visible[k]=true;
    }
    for(size_t k=0;k<s.nodes.size();++k){
        const auto &n=s.nodes[k];
        if(!n.active)continue;
        if((n.metadata.version!=0)!=objects[k])return fail(k,"Object index inconsistent");
        if((n.mesh>=0&&n.metadata.visible)!=visible[k])return fail(k,"Render index inconsistent");
        if(!objects[k]||n.metadata.kind!=assets::ObjectKind::room)continue;
        if(n.metadata.id.empty()||!n.hasBounds||n.mesh<0||size_t(n.mesh)>=s.geometry.meshes.size())return fail(k,"Room requires mesh bounds and ID");
        for(int i=0;i<3;++i)if(!std::isfinite(n.minimum[i])||!std::isfinite(n.maximum[i])||n.minimum[i]>n.maximum[i])return fail(k,"Invalid room bounds");
        Room r;r.id=RoomId(w.rooms.size()+1);r.node=k;r.name=n.metadata.id;r.minimum=n.minimum;r.maximum=n.maximum;
        if(!w.roomIds.emplace(r.name,r.id).second)return fail(k,"Duplicate room ID");
        w.nodeRooms[k]=r.id;w.rooms.push_back(std::move(r));
    }
    for(size_t k=0;k<s.nodes.size();++k){
        const auto &n=s.nodes[k];if(!n.active)continue;
        const auto &m=n.metadata;
        if(objects[k]&&m.kind!=assets::ObjectKind::room){
            if(m.room.empty()){
                if(m.roomNode!=-1)return fail(k,"Unexpected resolved room reference");
            }else{
                if(m.roomNode<0||size_t(m.roomNode)>=s.nodes.size())return fail(k,"Unresolved room reference");
                RoomId id=w.nodeRooms[size_t(m.roomNode)];
                const auto *r=w.find(id);
                if(!r||r->node!=size_t(m.roomNode)||r->name!=m.room)return fail(k,"Room reference mismatch");
                w.nodeRooms[k]=id;
            }
        }
        if(objects[k]&&m.kind==assets::ObjectKind::portal)w.portalNodes.push_back(k);
        RoomId id=w.nodeRooms[k];
        if(objects[k]){
            if(id)w.rooms[id-1].objects.push_back(k);else w.unassignedObjects.push_back(k);
        }
        if(visible[k]){
            if(id)w.rooms[id-1].renderNodes.push_back(k);else w.unassignedRenderNodes.push_back(k);
        }
    }
    out=std::move(w);return true;
}
}
