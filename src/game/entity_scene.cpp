// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/entity_scene.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::game {
namespace {
using K=assets::ObjectKind;
std::optional<EntityKind> kind(K k){
    switch(k){
    case K::player_spawn:return EntityKind::player;
    case K::enemy_spawn:return EntityKind::enemy;
    case K::door:return EntityKind::door;
    case K::elevator:return EntityKind::elevator;
    case K::keycard_reader:return EntityKind::keycardReader;
    case K::pickup:return EntityKind::pickup;
    case K::trigger:return EntityKind::trigger;
    default:return {};
    }
}
// Decompose column-major affine world matrix. Reject shear, rather than
// silently losing the authored geometry transform when later moving it.
bool transform(const reluva::gfx::Mat4& m,EntityTransform& out){
    for(float x:m)if(!std::isfinite(x))return false;
    if(m[3]!=0||m[7]!=0||m[11]!=0||m[15]!=1)return false;
    double r[3][3]{};
    for(int c=0;c<3;++c){
        double len=std::hypot(double(m[4*c]),double(m[4*c+1]),double(m[4*c+2]));
        if(len<1e-6||len>1e4)return false;
        out.scale[c]=float(len);out.position[c]=m[12+c];
        for(int row=0;row<3;++row)r[row][c]=m[4*c+row]/len;
    }
    for(int a=0;a<3;++a)for(int b=a+1;b<3;++b){
        double dot=0;for(int j=0;j<3;++j)dot+=r[j][a]*r[j][b];
        if(std::abs(dot)>1e-5)return false;
    }
    double det=r[0][0]*(r[1][1]*r[2][2]-r[1][2]*r[2][1])
              -r[0][1]*(r[1][0]*r[2][2]-r[1][2]*r[2][0])
              +r[0][2]*(r[1][0]*r[2][1]-r[1][1]*r[2][0]);
    if(std::abs(std::abs(det)-1)>1e-5)return false;
    if(det<0){out.scale[0]=-out.scale[0];for(int j=0;j<3;++j)r[j][0]=-r[j][0];}
    double x,y,z,w,trace=r[0][0]+r[1][1]+r[2][2];
    if(trace>0){
        double s=2*std::sqrt(trace+1);w=.25*s;x=(r[2][1]-r[1][2])/s;y=(r[0][2]-r[2][0])/s;z=(r[1][0]-r[0][1])/s;
    }else if(r[0][0]>=r[1][1]&&r[0][0]>=r[2][2]){
        double s=2*std::sqrt(1+r[0][0]-r[1][1]-r[2][2]);x=.25*s;y=(r[0][1]+r[1][0])/s;z=(r[0][2]+r[2][0])/s;w=(r[2][1]-r[1][2])/s;
    }else if(r[1][1]>=r[2][2]){
        double s=2*std::sqrt(1+r[1][1]-r[0][0]-r[2][2]);y=.25*s;x=(r[0][1]+r[1][0])/s;z=(r[1][2]+r[2][1])/s;w=(r[0][2]-r[2][0])/s;
    }else{
        double s=2*std::sqrt(1+r[2][2]-r[0][0]-r[1][1]);z=.25*s;x=(r[0][2]+r[2][0])/s;y=(r[1][2]+r[2][1])/s;w=(r[1][0]-r[0][1])/s;
    }
    double n=std::sqrt(x*x+y*y+z*z+w*w);
    if(!std::isfinite(n)||n<.5)return false;
    out.rotation={float(x/n),float(y/n),float(z/n),float(w/n)};
    return validTransform(out);
}
}
const char* kindName(EntityKind k){
    switch(k){
    case EntityKind::generic:return "generic";case EntityKind::player:return "player";
    case EntityKind::enemy:return "enemy";case EntityKind::door:return "door";
    case EntityKind::elevator:return "elevator";case EntityKind::keycardReader:return "keycard_reader";
    case EntityKind::pickup:return "pickup";case EntityKind::trigger:return "trigger";
    }
    return "unknown";
}
const EntityBinding* EntityScene::binding(EntityId id)const{
    const auto* e=registry.get(id);
    if(!e||!e->spec.sceneNode)return nullptr;
    auto node=*e->spec.sceneNode;
    auto i=std::lower_bound(bindings.begin(),bindings.end(),node,[](const EntityBinding& b,size_t n){return b.node<n;});
    return i!=bindings.end()&&i->node==node&&i->entity==id?&*i:nullptr;
}
bool importEntities(const assets::StaticScene& scene,std::unique_ptr<EntityScene>& out,std::string& error){
    error.clear();auto next=std::make_unique<EntityScene>();
    next->nodeEntities.resize(scene.nodes.size());
    auto fail=[&](size_t n,const char* msg){error="Entity node "+std::to_string(n)+": "+msg;return false;};
    // Scan source indices, not render instances: hidden gameplay helpers
    // remain enabled, and inactive scene nodes never become entities.
    for(size_t n=0;n<scene.nodes.size();++n){
        const auto& node=scene.nodes[n];const auto& m=node.metadata;
        if(!node.active||!m.version)continue;
        auto k=kind(m.kind);if(!k)continue;
        if(m.version!=1||m.id.empty())return fail(n,"Invalid authored metadata");
        EntitySpec spec;spec.name=m.id;spec.kind=*k;spec.sceneNode=n;
        if(!transform(node.world,spec.transform))return fail(n,"World transform is not supported TRS");
        if(!next->registry.create(spec,next->nodeEntities[n],error))return false;
        EntityBinding b;b.node=n;b.entity=next->nodeEntities[n];b.key=m.key;b.resource=m.resource;
        b.visible=m.visible;b.authoredWorld=node.world;
        if(!m.room.empty()){
            if(m.roomNode<0||size_t(m.roomNode)>=scene.nodes.size())return fail(n,"Unresolved room");
            const auto& room=scene.nodes[size_t(m.roomNode)];
            if(!room.active||room.metadata.kind!=K::room||room.metadata.id!=m.room)return fail(n,"Invalid room");
            b.roomNode=size_t(m.roomNode);
        }
        next->bindings.push_back(std::move(b));
    }
    for(auto& b:next->bindings){
        const auto& m=scene.nodes[b.node].metadata;
        if(m.target.empty()){
            if(m.kind==K::keycard_reader)return fail(b.node,"Reader requires target");
            continue;
        }
        if(m.kind!=K::keycard_reader&&m.kind!=K::trigger)return fail(b.node,"Unexpected target");
        if(m.targetNode<0||size_t(m.targetNode)>=scene.nodes.size())return fail(b.node,"Unresolved target");
        size_t k=size_t(m.targetNode);
        if(k==b.node||scene.nodes[k].metadata.id!=m.target||!next->nodeEntities[k])return fail(b.node,"Target is not an active entity");
        b.target=next->nodeEntities[k];
        if(m.kind==K::keycard_reader){
            const auto& target=scene.nodes[k].metadata;
            if(target.kind!=K::door||m.key.empty()||(!target.key.empty()&&target.key!=m.key))
                return fail(b.node,"Invalid reader door/key");
        }
    }
    out=std::move(next);return true;
}
}
