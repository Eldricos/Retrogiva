// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/indoor_world.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
namespace retrogiva::world {
namespace {
using V=std::array<double,3>;
constexpr double weld=.00001,planeTolerance=.001;
V sub(V a,V b){for(int i=0;i<3;++i)a[i]-=b[i];return a;}
V cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double length(V a){return std::hypot(a[0],a[1],a[2]);}
V asDouble(const reluva::gfx::Vec3 &p){return {p[0],p[1],p[2]};}
// The room helper center is computed from its exact transformed local bounds
// (equal to the center of the conservative world AABB).
V center(const Room &r){V c{};for(int i=0;i<3;++i)c[i]=double(r.minimum[i])*.5+double(r.maximum[i])*.5;return c;}
}
bool makePortal(const assets::StaticMesh &mesh,const assets::SceneNode &node,const Room &from,const Room &to,Portal &out,std::string &error){
    auto fail=[&](const char *s){error=s;return false;};
    // Small authored surface: triangle disk, one convex perimeter, no holes.
    // Weld position duplicates caused by UV seams or primitive splitting.
    std::vector<reluva::gfx::Vec3> points;
    std::vector<std::array<size_t,3>> triangles;
    size_t indexCount=0;
    for(const auto &p:mesh.primitives){
        if(p.indices.empty()||p.indices.size()%3||p.indices.size()>384-indexCount)return fail("Portal triangle budget exceeded or invalid indices");
        indexCount+=p.indices.size();
        for(size_t i=0;i<p.indices.size();i+=3){
            std::array<size_t,3> tri{};
            for(int j=0;j<3;++j){
                auto index=p.indices[i+j];if(index>=p.vertices.size())return fail("Portal index out of range");
                const auto &v=p.vertices[index];
                auto pos=reluva::gfx::transformPoint(node.world,{v.pos[0],v.pos[1],v.pos[2]});
                for(float x:pos)if(!std::isfinite(x))return fail("Nonfinite portal position");
                size_t k=0;for(;k<points.size();++k)if(length(sub(asDouble(pos),asDouble(points[k])))<=weld)break;
                if(k==points.size()){if(k==64)return fail("Portal vertex budget exceeded");points.push_back(pos);}
                tri[j]=k;
            }
            if(tri[0]==tri[1]||tri[0]==tri[2]||tri[1]==tri[2])return fail("Degenerate portal triangle");
            triangles.push_back(tri);
        }
    }
    if(triangles.empty())return fail("Empty portal");
    const auto &first=triangles.front();
    V origin=asDouble(points[first[0]]);
    V n=cross(sub(asDouble(points[first[1]]),origin),sub(asDouble(points[first[2]]),origin));
    double magnitude=length(n);if(magnitude<=1e-10)return fail("Degenerate portal plane");
    for(auto &x:n)x/=magnitude;
    for(const auto &p:points)if(std::abs(dot(n,sub(asDouble(p),origin)))>planeTolerance)return fail("Nonplanar portal");
    // Orient the surface toward the destination room, independent of authored winding.
    V a=center(from),b=center(to);
    double sideA=dot(n,sub(a,origin)),sideB=dot(n,sub(b,origin));
    if(sideA*sideB>=0||std::abs(sideA)<=planeTolerance||std::abs(sideB)<=planeTolerance)return fail("Portal plane must separate room centers");
    if(sideA>0)for(auto &x:n)x=-x;
    for(const auto &p:points)if(!from.boundary.contains(p,.02)||!to.boundary.contains(p,.02))return fail("Portal must lie within both room boundaries");
    // Undirected edge incidence, orient each triangle consistently with n.
    struct Edge {unsigned count=0;size_t from=0,to=0;};
    std::map<std::pair<size_t,size_t>,Edge> edges;
    double triangleArea=0;
    std::set<std::array<size_t,3>> unique;
    for(auto t:triangles){
        auto sorted=t;std::sort(sorted.begin(),sorted.end());if(!unique.insert(sorted).second)return fail("Duplicate portal triangle");
        double area=dot(n,cross(sub(asDouble(points[t[1]]),asDouble(points[t[0]])),sub(asDouble(points[t[2]]),asDouble(points[t[0]]))));
        if(std::abs(area)<=1e-10)return fail("Degenerate portal triangle area");
        if(area<0)std::swap(t[1],t[2]);
        triangleArea+=std::abs(area);
        for(int i=0;i<3;++i){
            size_t x=t[i],y=t[(i+1)%3];auto &e=edges[{std::min(x,y),std::max(x,y)}];
            if(++e.count>2)return fail("Nonmanifold portal");
            if(e.count==1){e.from=x;e.to=y;}else if(e.from!=y||e.to!=x)return fail("Overlapping portal triangles");
        }
    }
    std::map<size_t,size_t> next;
    std::set<size_t> incoming;
    for(const auto &[key,e]:edges)if(e.count==1){
        if(!next.emplace(e.from,e.to).second||!incoming.insert(e.to).second)return fail("Branching portal boundary");
    }
    if(next.size()<3)return fail("Missing portal boundary");
    std::vector<size_t> loop;
    size_t start=next.begin()->first,k=start;
    do{
        if(loop.size()>=next.size()||!next.contains(k))return fail("Broken portal boundary");
        loop.push_back(k);k=next.at(k);
    }while(k!=start);
    if(loop.size()!=next.size())return fail("Portal must have one boundary without holes");
    // Every vertex must be on or inside every oriented boundary edge.
    // This rejects concave and self-crossing perimeters, not just local turns.
    double polygonArea=0;
    for(size_t i=0;i<loop.size();++i){
        V x=asDouble(points[loop[i]]),y=asDouble(points[loop[(i+1)%loop.size()]]);
        V edge=sub(y,x);double len=length(edge);
        if(len<=weld)return fail("Degenerate portal edge");
        for(const auto &p:points)if(dot(n,cross(edge,sub(asDouble(p),x))) < -weld*len)return fail("Nonconvex portal");
        polygonArea+=dot(n,cross(sub(x,origin),sub(y,origin)));
    }
    if(polygonArea<=1e-10||std::abs(polygonArea-triangleArea)>std::max(1e-9,polygonArea*1e-5))return fail("Portal triangles do not cover boundary exactly");
    out.normal=n;out.distance=dot(n,origin);
    for(auto i:loop)out.polygon.push_back(points[i]);
    return true;
}
const Portal *IndoorWorld::portal(PortalId id)const{return id&&size_t(id)<=portals.size()?&portals[id-1]:nullptr;}
PortalId IndoorWorld::portal(std::string_view name)const{auto i=portalIds.find(name);return i==portalIds.end()?noPortal:i->second;}
bool IndoorWorld::setOpen(PortalId id,bool open){if(!portal(id))return false;portals[id-1].open=open;return true;}
std::vector<RoomId> IndoorWorld::connected(RoomId start)const{
    if(!find(start))return {};
    std::vector<bool> seen(rooms.size()+1,false);
    std::vector<RoomId> pending{start};seen[start]=true;
    for(size_t i=0;i<pending.size();++i){
        for(auto id:find(pending[i])->portals){
            const auto *p=portal(id);if(!p||!p->open)continue;
            auto to=p->other(pending[i]);
            if(find(to)&&!seen[to]){seen[to]=true;pending.push_back(to);}
        }
    }
    std::sort(pending.begin(),pending.end());return pending;
}
}
