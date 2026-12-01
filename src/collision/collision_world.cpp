// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/collision_world.h"
#include <algorithm>
#include <cmath>
#include <set>
namespace retrogiva::collision {
namespace {
constexpr size_t maxTriangles=1000000,maxNodes=65536;
constexpr double maxCoordinate=1000000.;
bool finitePoint(const Vec3 &v){
    for(float x:v)if(!std::isfinite(x)||std::abs(double(x))>maxCoordinate)return false;
    return true;
}
void include(Bounds &b,const Vec3 &v,bool &has){
    if(!has){b.minimum=b.maximum=v;has=true;return;}
    for(int i=0;i<3;++i){b.minimum[i]=std::min(b.minimum[i],v[i]);b.maximum[i]=std::max(b.maximum[i],v[i]);}
}
double determinant(const reluva::gfx::Mat4 &m){
    return double(m[0])*(double(m[5])*m[10]-double(m[9])*m[6])
        -double(m[4])*(double(m[1])*m[10]-double(m[9])*m[2])
        +double(m[8])*(double(m[1])*m[6]-double(m[5])*m[2]);
}
bool transform(const reluva::gfx::Mat4 &m,const reluva::gfx::Vertex &v,Vec3 &out){
    for(int i=0;i<3;++i){
        double p=double(m[i])*v.pos[0]+double(m[i+4])*v.pos[1]+double(m[i+8])*v.pos[2]+m[i+12];
        if(!std::isfinite(p)||std::abs(p)>maxCoordinate)return false;
        out[i]=float(p);
    }
    return finitePoint(out);
}
bool normal(Triangle &t){
    std::array<double,3> a{},b{};
    for(int i=0;i<3;++i){a[i]=double(t.vertices[1][i])-t.vertices[0][i];b[i]=double(t.vertices[2][i])-t.vertices[0][i];}
    std::array<double,3> n{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    double len=std::hypot(n[0],n[1],n[2]);
    // Reject zero area and effectively zero-size collision surfaces.
    if(!std::isfinite(len)||len<1e-10)return false;
    for(int i=0;i<3;++i)t.normal[i]=float(n[i]/len);
    return true;
}
}
bool build(const assets::StaticScene &s,CollisionWorld &out,std::string &error,bool includeDoors){
    out={};error.clear();CollisionWorld result;
    auto fail=[&](size_t node,const char *message){error="Collision node "+std::to_string(node)+": "+message;return false;};
    if(s.nodes.size()>maxNodes){error="Collision node budget exceeded";return false;}
    std::set<std::string> ids;
    // Iterate active scene nodes in source order. Do not consult renderInstances:
    // collision helpers are deliberately invisible by default.
    for(size_t k=0;k<s.nodes.size();++k){
        const auto &n=s.nodes[k];const auto &m=n.metadata;
        if(!n.active||(m.kind!=assets::ObjectKind::collision&&!(includeDoors&&(m.kind==assets::ObjectKind::door||m.kind==assets::ObjectKind::elevator))))continue;
        if(m.version!=1||m.id.empty()||!ids.insert(m.id).second)return fail(k,"Invalid or duplicate collision ID");
        if(n.mesh<0||size_t(n.mesh)>=s.geometry.meshes.size())return fail(k,"Missing collision mesh");
        for(float v:n.world)if(!std::isfinite(v))return fail(k,"Nonfinite transform");
        if(n.world[3]!=0||n.world[7]!=0||n.world[11]!=0||n.world[15]!=1)return fail(k,"Nonaffine transform");
        const double det=determinant(n.world);
        if(!std::isfinite(det)||det==0)return fail(k,"Singular transform");
        Source source;source.node=k;source.id=m.id;source.room=m.room;source.firstTriangle=result.triangles.size();
        bool sourceBounds=false;
        const auto &mesh=s.geometry.meshes[size_t(n.mesh)];
        if(mesh.primitives.empty())return fail(k,"Empty collision mesh");
        for(size_t pi=0;pi<mesh.primitives.size();++pi){
            const auto &p=mesh.primitives[pi];
            if(p.indices.empty()||p.indices.size()%3||p.vertices.empty())return fail(k,"Invalid triangle list");
            if(p.indices.size()/3>maxTriangles-result.triangles.size())return fail(k,"Triangle budget exceeded");
            for(size_t j=0;j<p.indices.size();j+=3){
                Triangle t;t.source=result.sources.size();t.primitive=pi;t.triangle=j/3;
                for(int c=0;c<3;++c){
                    auto index=p.indices[j+c];
                    if(index>=p.vertices.size())return fail(k,"Index outside vertex array");
                    if(!transform(n.world,p.vertices[index],t.vertices[c]))return fail(k,"Invalid world position");
                }
                if(det<0)std::swap(t.vertices[1],t.vertices[2]);
                if(!normal(t))return fail(k,"Degenerate collision triangle");
                bool triBounds=false;
                for(const auto &v:t.vertices){
                    include(t.bounds,v,triBounds);include(source.bounds,v,sourceBounds);include(result.bounds,v,result.hasBounds);
                }
                result.triangles.push_back(t);
            }
        }
        source.triangleCount=result.triangles.size()-source.firstTriangle;
        result.sources.push_back(std::move(source));
    }
    out=std::move(result);return true;
}
}
