// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/indoor_world.h"
#include <cmath>
#include <algorithm>
#include <limits>
namespace retrogiva::world {
bool makePortal(const assets::StaticMesh&,const assets::SceneNode&,const Room&,const Room&,Portal&,std::string&);
namespace {
bool volumeFor(const assets::StaticMesh &mesh,const reluva::gfx::Mat4 &m,RoomVolume &out){
    RoomVolume v;
    bool first=true;
    for(const auto &p:mesh.primitives){
        for(int i=0;i<3;++i){
            if(!std::isfinite(p.minimum[i])||!std::isfinite(p.maximum[i])||p.minimum[i]>p.maximum[i])return false;
            if(first){v.minimum[i]=p.minimum[i];v.maximum[i]=p.maximum[i];}
            else{v.minimum[i]=std::min(v.minimum[i],double(p.minimum[i]));v.maximum[i]=std::max(v.maximum[i],double(p.maximum[i]));}
        }
        first=false;
    }
    if(first)return false;
    for(float x:m)if(!std::isfinite(x))return false;
    if(m[3]!=0||m[7]!=0||m[11]!=0||m[15]!=1)return false;
    const double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],i=m[10];
    // Adjugate, row-major. Use double intermediates.
    std::array<double,9> adj{e*i-f*h,c*h-b*i,b*f-c*e,
                             f*g-d*i,a*i-c*g,c*d-a*f,
                             d*h-e*g,b*g-a*h,a*e-b*d};
    const double det=a*adj[0]+b*adj[3]+c*adj[6];
    if(!std::isfinite(det)||det==0)return false;
    v.volume=std::abs(det);
    for(int axis=0;axis<3;++axis){
        v.origin[axis]=m[12+axis];
        for(int j=0;j<3;++j){v.inverse[axis*3+j]=adj[axis*3+j]/det;if(!std::isfinite(v.inverse[axis*3+j]))return false;}
        v.rowLength[axis]=std::hypot(v.inverse[axis*3],v.inverse[axis*3+1],v.inverse[axis*3+2]);
        const double extent=v.maximum[axis]-v.minimum[axis];
        // Reject thickness under 1 mm measured perpendicular to each face.
        if(!std::isfinite(v.rowLength[axis])||v.rowLength[axis]<=0||extent/v.rowLength[axis]<.001)return false;
        v.volume*=extent;
    }
    if(!std::isfinite(v.volume)||v.volume<=0)return false;
    out=v;return true;
}
}
bool RoomVolume::contains(const reluva::gfx::Vec3 &p,double tolerance)const{
    if(!std::isfinite(tolerance)||tolerance<0||volume<=0)return false;
    std::array<double,3> delta{};
    for(int i=0;i<3;++i){if(!std::isfinite(p[i]))return false;delta[i]=double(p[i])-origin[i];}
    for(int i=0;i<3;++i){
        double x=0;for(int j=0;j<3;++j)x+=inverse[i*3+j]*delta[j];
        // Convert world metres into local coordinate distance from a face.
        double pad=tolerance*rowLength[i];
        if(!std::isfinite(x)||!std::isfinite(pad)||x<minimum[i]-pad||x>maximum[i]+pad)return false;
    }
    return true;
}
RoomId IndoorWorld::locate(const reluva::gfx::Vec3 &point,RoomId previous,double exitTolerance)const{
    if(!std::isfinite(exitTolerance)||exitTolerance<0)return noRoom;
    if(const auto *r=find(previous);r&&r->boundary.contains(point,exitTolerance))return previous;
    const Room *best=nullptr;
    for(const auto &r:rooms)if(r.boundary.contains(point)&&(!best||r.boundary.volume<best->boundary.volume||
        (r.boundary.volume==best->boundary.volume&&r.id<best->id)))best=&r;
    return best?best->id:noRoom;
}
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
        if(!volumeFor(s.geometry.meshes[size_t(n.mesh)],n.world,r.boundary))return fail(k,"Invalid room volume: use a nondegenerate box helper");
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
    for(size_t k:w.portalNodes){
        const auto &n=s.nodes[k];const auto &m=n.metadata;
        auto from=w.nodeRooms[k];
        auto to=w.find(m.roomTo);
        const auto *a=w.find(from),*b=w.find(to);
        if(!a||!b||from==to||m.roomToNode<0||b->node!=size_t(m.roomToNode))return fail(k,"Invalid portal endpoints");
        if(n.mesh<0||size_t(n.mesh)>=s.geometry.meshes.size()||m.id.empty())return fail(k,"Portal requires mesh and ID");
        Portal p;p.id=PortalId(w.portals.size()+1);p.node=k;p.name=m.id;p.from=from;p.to=to;
        if(!makePortal(s.geometry.meshes[size_t(n.mesh)],n,*a,*b,p,error)){error="Node "+std::to_string(k)+": "+error;return false;}
        if(!w.portalIds.emplace(p.name,p.id).second)return fail(k,"Duplicate portal ID");
        w.rooms[from-1].portals.push_back(p.id);w.rooms[to-1].portals.push_back(p.id);
        w.portals.push_back(std::move(p));
    }
    out=std::move(w);return true;
}
}
