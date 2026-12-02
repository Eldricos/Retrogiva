// SPDX-License-Identifier: GPL-3.0-or-later
#include "navigation/navmesh.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
namespace retrogiva::navigation {
namespace {
using Key=std::array<int64_t,3>;
using Edge=std::pair<Key,Key>;
struct HalfEdge {size_t triangle,edge;bool forward;bool paired=false;};
bool finite(const Vec3& p){for(float x:p)if(!std::isfinite(x)||std::abs(x)>1000000.f)return false;return true;}
bool vertex(const reluva::gfx::Mat4& m,const reluva::gfx::Vertex& v,Key& key,Vec3& p){
    for(int i=0;i<3;++i){
        double x=double(m[i])*v.pos[0]+double(m[i+4])*v.pos[1]+double(m[i+8])*v.pos[2]+m[i+12];
        if(!std::isfinite(x)||std::abs(x)>1000000.)return false;
        key[i]=std::llround(x/weldGrid);p[i]=float(key[i]*weldGrid);
    }
    return true;
}
double areaXZ(const Vec3& a,const Vec3& b,const Vec3& c){
    return (double(b[0])-a[0])*(double(c[2])-a[2])-(double(b[2])-a[2])*(double(c[0])-a[0]);
}
}
bool NavMesh::build(const assets::StaticScene& scene,std::string& error){
    error.clear();NavMesh next;
    std::map<Edge,HalfEdge> edges;
    std::set<std::array<Key,3>> faces;
    std::set<std::string> ids;
    auto fail=[&](size_t node,const char* why){error="Navigation node "+std::to_string(node)+": "+why;return false;};
    for(size_t n=0;n<scene.nodes.size();++n){
        const auto& node=scene.nodes[n];const auto& m=node.metadata;
        if(!node.active||m.kind!=assets::ObjectKind::navigation)continue;
        if(m.version!=1||m.id.empty()||!ids.insert(m.id).second)return fail(n,"Invalid or duplicate ID");
        if(node.mesh<0||size_t(node.mesh)>=scene.geometry.meshes.size())return fail(n,"Missing mesh");
        for(float x:node.world)if(!std::isfinite(x))return fail(n,"Nonfinite transform");
        const auto& a=node.world;
        if(a[3]!=0||a[7]!=0||a[11]!=0||a[15]!=1)return fail(n,"Nonaffine transform");
        double det=double(a[0])*(double(a[5])*a[10]-double(a[9])*a[6])-double(a[4])*(double(a[1])*a[10]-double(a[9])*a[2])+double(a[8])*(double(a[1])*a[6]-double(a[5])*a[2]);
        if(!std::isfinite(det)||det==0)return fail(n,"Singular transform");
        const auto& mesh=scene.geometry.meshes[size_t(node.mesh)];
        if(mesh.primitives.empty())return fail(n,"Empty mesh");
        ++next.sources_;
        for(const auto& p:mesh.primitives){
            if(p.indices.empty()||p.indices.size()%3||p.indices.size()/3>maxTriangles-next.triangles_.size())return fail(n,"Invalid triangle list or budget exceeded");
            for(size_t i=0;i<p.indices.size();i+=3){
                Triangle t;t.node=n;std::array<Key,3> keys;
                for(int j=0;j<3;++j){
                    auto index=p.indices[i+j];
                    if(index>=p.vertices.size()||!vertex(a,p.vertices[index],keys[j],t.vertices[j]))return fail(n,"Invalid vertex");
                }
                auto sorted=keys;std::sort(sorted.begin(),sorted.end());
                if(sorted[0]==sorted[1]||sorted[1]==sorted[2]||!faces.insert(sorted).second)return fail(n,"Collapsed or duplicate triangle");
                // Normalize winding to positive Y, irrespective of source winding.
                double crossY=-areaXZ(t.vertices[0],t.vertices[1],t.vertices[2]);
                if(crossY<0){std::swap(t.vertices[1],t.vertices[2]);std::swap(keys[1],keys[2]);crossY=-crossY;}
                const auto& u=t.vertices[0];const auto& b=t.vertices[1];const auto& c=t.vertices[2];
                double ux=double(b[0])-u[0],uy=double(b[1])-u[1],uz=double(b[2])-u[2];
                double vx=double(c[0])-u[0],vy=double(c[1])-u[1],vz=double(c[2])-u[2];
                double len=std::hypot(uy*vz-uz*vy,crossY,ux*vy-uy*vx);
                if(len<1e-8||crossY/len<.70710678)return fail(n,"Degenerate or slope exceeds 45 degrees");
                for(int j=0;j<3;++j)t.center[j]=(u[j]+b[j]+c[j])/3.f;
                size_t index=next.triangles_.size();
                next.triangles_.push_back(t);
                for(size_t j=0;j<3;++j){
                    auto k=keys[j],l=keys[(j+1)%3];bool forward=k<l;
                    Edge edge=forward?Edge{k,l}:Edge{l,k};
                    auto [it,inserted]=edges.emplace(edge,HalfEdge{index,j,forward});
                    if(!inserted){
                        auto& other=it->second;
                        if(other.paired||other.forward==forward)return fail(n,"Nonmanifold or overlapping shared edge");
                        next.triangles_[index].neighbours[j]=other.triangle;
                        next.triangles_[other.triangle].neighbours[other.edge]=index;
                        other.paired=true;++next.links_;
                    }
                }
            }
        }
    }
    std::vector<size_t> pending;
    for(size_t i=0;i<next.triangles_.size();++i){
        if(next.triangles_[i].component)continue;
        auto id=++next.components_;
        next.triangles_[i].component=id;pending.push_back(i);
        while(!pending.empty()){
            auto k=pending.back();pending.pop_back();
            for(auto j:next.triangles_[k].neighbours)if(j!=noTriangle&&!next.triangles_[j].component){
                next.triangles_[j].component=id;pending.push_back(j);
            }
        }
    }
    // Explicit opt-in convention: nav_gate_<door id> names a bridge mesh.
    // Each bridge must join at least two distinct non-bridge navigation nodes.
    next.triangleGate_.assign(next.triangles_.size(),noTriangle);
    std::map<size_t,size_t> bridge;
    for(size_t n=0;n<scene.nodes.size();++n){
        const auto& node=scene.nodes[n];const auto& m=node.metadata;
        if(!node.active||m.kind!=assets::ObjectKind::navigation||!m.id.starts_with("nav_gate_"))continue;
        auto id=m.id.substr(9);size_t door=noTriangle;
        for(size_t j=0;j<scene.nodes.size();++j){
            const auto& d=scene.nodes[j];
            if(d.active&&d.metadata.kind==assets::ObjectKind::door&&d.metadata.id==id){door=j;break;}
        }
        if(door==noTriangle)return fail(n,"Missing bridge door");
        if(std::find(next.doorNodes_.begin(),next.doorNodes_.end(),door)!=next.doorNodes_.end())return fail(n,"Duplicate bridge door");
        bridge[n]=next.gates_.size();next.gates_.push_back({door,false});next.doorNodes_.push_back(door);
    }
    for(size_t i=0;i<next.triangles_.size();++i){
        auto it=bridge.find(next.triangles_[i].node);
        if(it!=bridge.end())next.triangleGate_[i]=it->second;
    }
    for(const auto& [node,gate]:bridge){
        std::set<size_t> adjacent;
        for(size_t i=0;i<next.triangles_.size();++i)if(next.triangleGate_[i]==gate)
            for(auto j:next.triangles_[i].neighbours)if(j!=noTriangle&&next.triangleGate_[j]==noTriangle)adjacent.insert(next.triangles_[j].node);
        if(adjacent.size()<2)return fail(node,"Bridge must join two navigation nodes");
    }
    *this=std::move(next);return true;
}
bool NavMesh::setDoor(size_t node,bool open){
    for(auto& gate:gates_)if(gate.node==node){
        if(gate.open!=open){gate.open=open;++revision_;}
        return true;
    }
    return false;
}
bool NavMesh::edgeOpen(size_t a,size_t b)const{
    if(a>=triangles_.size()||b>=triangles_.size())return false;
    auto x=triangleGate_[a],y=triangleGate_[b];
    // Permit leaving a bridge after closure, but not entering it.
    // Physical collision remains authoritative, including on the bridge.
    return y==noTriangle||x==y||gates_[y].open;
}
bool NavMesh::nearestReachable(const Vec3& start,const Vec3& goal,double limit,std::optional<Location>& out)const{
    out.reset();std::optional<Location> from;
    if(!finite(goal)||!std::isfinite(limit)||limit<0||!locate(start,.25,from))return false;
    if(!from)return true;
    std::vector<unsigned char> seen(triangles_.size());std::vector<size_t> pending{from->triangle};
    seen[from->triangle]=1;double best=limit*limit;
    for(size_t k=0;k<pending.size();++k){
        size_t i=pending[k];const auto& t=triangles_[i];
        auto& a=t.vertices[0];auto& b=t.vertices[1];auto& c=t.vertices[2];
        double total=areaXZ(a,b,c),u=areaXZ(goal,b,c)/total,v=areaXZ(a,goal,c)/total,w=1-u-v;
        Vec3 p{};
        if(u>=0&&v>=0&&w>=0)p={goal[0],float(u*a[1]+v*b[1]+w*c[1]),goal[2]};
        else{
            double edgeBest=1e30;
            for(int j=0;j<3;++j){
                const auto& x=t.vertices[j];const auto& y=t.vertices[(j+1)%3];
                double dx=double(y[0])-x[0],dz=double(y[2])-x[2];
                double q=std::clamp(((goal[0]-x[0])*dx+(goal[2]-x[2])*dz)/(dx*dx+dz*dz),0.,1.);
                Vec3 point{};for(int axis=0;axis<3;++axis)point[axis]=float(x[axis]+q*(y[axis]-x[axis]));
                double d=std::hypot(double(point[0])-goal[0],double(point[2])-goal[2]);
                if(d<edgeBest){edgeBest=d;p=point;}
            }
        }
        // Small interior inset keeps a selected point on its reachable side.
        for(int axis=0;axis<3;++axis)p[axis]=p[axis]*.99f+t.center[axis]*.01f;
        double dx=double(p[0])-goal[0],dy=double(p[1])-goal[1],dz=double(p[2])-goal[2];
        double score=dx*dx+dy*dy+dz*dz;
        if(score<=best&&std::abs(dy)<=.25){best=score;out=Location{i,t.component,p,std::abs(dy)};}
        for(auto j:t.neighbours)if(j!=noTriangle&&!seen[j]&&edgeOpen(i,j)){seen[j]=1;pending.push_back(j);}
    }
    return true;
}
bool NavMesh::locate(const Vec3& p,double maxVertical,std::optional<Location>& out)const{
    out.reset();if(!finite(p)||!std::isfinite(maxVertical)||maxVertical<0||maxVertical>1000000)return false;
    for(size_t i=0;i<triangles_.size();++i){
        const auto& t=triangles_[i];const auto& a=t.vertices[0];const auto& b=t.vertices[1];const auto& c=t.vertices[2];
        double total=areaXZ(a,b,c);
        double u=areaXZ(p,b,c)/total,v=areaXZ(a,p,c)/total,w=1-u-v;
        if(u< -1e-7||v< -1e-7||w< -1e-7)continue;
        double y=u*a[1]+v*b[1]+w*c[1],d=std::abs(y-p[1]);
        if(d>maxVertical||(out&&d>=out->verticalDistance-1e-8))continue;
        out=Location{i,t.component,{p[0],float(y),p[2]},d};
    }
    return true;
}
}
