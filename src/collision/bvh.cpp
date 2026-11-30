// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/bvh.h"
#include <algorithm>
#include <cmath>
#include <numeric>
namespace retrogiva::collision {
namespace {
using D3=std::array<double,3>;
constexpr double maxCoordinate=1000000.,maxRayDistance=4000000.;
constexpr uint32_t leafSize=8;
bool finite(const Vec3& v){for(float x:v)if(!std::isfinite(x))return false;return true;}
bool point(const Vec3& v){for(float x:v)if(!std::isfinite(x)||std::abs(double(x))>maxCoordinate)return false;return true;}
bool valid(const Bounds& b){
    if(!finite(b.minimum)||!finite(b.maximum))return false;
    for(int i=0;i<3;++i)if(b.minimum[i]>b.maximum[i])return false;
    return true;
}
D3 toD(const Vec3& v){return {v[0],v[1],v[2]};}
D3 sub(const D3&a,const D3&b){return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};}
D3 cross(const D3&a,const D3&b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(const D3&a,const D3&b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
double length(const D3&v){return std::hypot(v[0],v[1],v[2]);}
void merge(Bounds&a,const Bounds&b){
    for(int i=0;i<3;++i){a.minimum[i]=std::min(a.minimum[i],b.minimum[i]);a.maximum[i]=std::max(a.maximum[i],b.maximum[i]);}
}
bool overlaps(const Bounds&a,const Bounds&b){
    for(int i=0;i<3;++i)if(a.maximum[i]<b.minimum[i]||a.minimum[i]>b.maximum[i])return false;
    return true;
}
double center(const Bounds&b,int axis){return (double(b.minimum[axis])+b.maximum[axis])*.5;}
// Conservative slab intersection, including zero direction and flat boxes.
bool slab(const Bounds&b,const D3&o,const D3&d,double limit,double& near){
    near=0;double far=limit;
    for(int i=0;i<3;++i){
        // Roundoff guard only; ray/triangle test decides actual contact.
        double lo=double(b.minimum[i])-1e-7,hi=double(b.maximum[i])+1e-7;
        if(d[i]==0){if(o[i]<lo||o[i]>hi)return false;continue;}
        double a=(lo-o[i])/d[i],z=(hi-o[i])/d[i];if(a>z)std::swap(a,z);
        near=std::max(near,a);far=std::min(far,z);if(near>far)return false;
    }
    return true;
}
// Double precision two-sided Moller-Trumbore. Relative parallel threshold;
// closed edges and endpoints with small rounding tolerance.
bool intersect(const Triangle&t,const D3&o,const D3&d,double limit,RayHit& h){
    const D3 a=toD(t.vertices[0]),e1=sub(toD(t.vertices[1]),a),e2=sub(toD(t.vertices[2]),a);
    const D3 p=cross(d,e2);const double det=dot(e1,p);
    const double scale=length(cross(e1,e2));
    if(std::abs(det)<=scale*1e-12)return false;
    const D3 s=sub(o,a);double u=dot(s,p)/det;
    const D3 q=cross(s,e1);double v=dot(d,q)/det,tau=dot(e2,q)/det;
    constexpr double eps=1e-10;
    if(u< -eps||v< -eps||u+v>1+eps||tau< -eps||tau>limit+eps)return false;
    tau=std::clamp(tau,0.,limit);
    u=std::clamp(u,0.,1.);v=std::clamp(v,0.,1.-u);
    h.distance=tau;h.barycentric={1-u-v,u,v};h.source=t.source;
    const double sign=dot(toD(t.normal),d)>0?-1:1;
    for(int i=0;i<3;++i){h.position[i]=float(o[i]+d[i]*tau);h.normal[i]=float(sign*t.normal[i]);}
    return true;
}
}
bool Bvh::build(const CollisionWorld&w,std::string& error){
    triangles_.clear();order_.clear();nodes_.clear();error.clear();
    if(w.triangles.size()>1000000){error="BVH triangle budget exceeded";return false;}
    Bvh result;
    result.triangles_=w.triangles;
    for(auto& t:result.triangles_){
        if(t.source>=w.sources.size()){error="Invalid triangle source";return false;}
        for(const auto& v:t.vertices)if(!point(v)){error="Invalid triangle position";return false;}
        // Recompute bounds and normals rather than trust externally mutable world.
        t.bounds.minimum=t.bounds.maximum=t.vertices[0];
        for(const auto& v:t.vertices)merge(t.bounds,{v,v});
        auto n=cross(sub(toD(t.vertices[1]),toD(t.vertices[0])),sub(toD(t.vertices[2]),toD(t.vertices[0])));
        double len=length(n);if(!std::isfinite(len)||len<1e-10){error="Degenerate BVH triangle";return false;}
        for(int i=0;i<3;++i)t.normal[i]=float(n[i]/len);
    }
    result.order_.resize(result.triangles_.size());std::iota(result.order_.begin(),result.order_.end(),0u);
    if(!result.order_.empty())result.split(0,uint32_t(result.order_.size()));
    *this=std::move(result);return true;
}
uint32_t Bvh::split(uint32_t first,uint32_t count){
    uint32_t index=uint32_t(nodes_.size());
    Node n;n.first=first;n.count=count;n.bounds=triangles_[order_[first]].bounds;
    D3 lo{},hi{};for(int a=0;a<3;++a)lo[a]=hi[a]=center(n.bounds,a);
    for(uint32_t i=first+1;i<first+count;++i){
        const auto& b=triangles_[order_[i]].bounds;merge(n.bounds,b);
        for(int a=0;a<3;++a){double c=center(b,a);lo[a]=std::min(lo[a],c);hi[a]=std::max(hi[a],c);}
    }
    nodes_.push_back(n);
    if(count<=leafSize)return index;
    int axis=0;for(int a=1;a<3;++a)if(hi[a]-lo[a]>hi[axis]-lo[axis])axis=a;
    uint32_t mid=first+count/2;
    // Total order incl. ID tie break. Median split guarantees logarithmic depth
    // even for identical centroids; original triangle IDs never reordered.
    std::nth_element(order_.begin()+first,order_.begin()+mid,order_.begin()+first+count,
        [&](uint32_t a,uint32_t b){double x=center(triangles_[a].bounds,axis),y=center(triangles_[b].bounds,axis);return x==y?a<b:x<y;});
    uint32_t left=split(first,mid-first),right=split(mid,first+count-mid);
    nodes_[index].left=left;nodes_[index].right=right;nodes_[index].count=0;
    return index;
}
bool Bvh::overlap(const Bounds& b,std::vector<size_t>& out,QueryStats* stats)const{
    out.clear();if(stats)*stats={};if(!valid(b))return false;
    if(nodes_.empty())return true;
    std::vector<uint32_t> stack{0};
    while(!stack.empty()){
        auto id=stack.back();stack.pop_back();const auto& n=nodes_[id];if(stats)++stats->visitedNodes;
        if(!overlaps(n.bounds,b))continue;
        if(n.count){for(uint32_t j=n.first;j<n.first+n.count;++j){
            auto k=order_[j];if(stats)++stats->testedTriangles;if(overlaps(triangles_[k].bounds,b))out.push_back(k);
        }}else{stack.push_back(n.right);stack.push_back(n.left);}
    }
    std::sort(out.begin(),out.end());return true;
}
bool Bvh::cast(const D3&o,const D3&d,double limit,std::optional<RayHit>& hit,QueryStats* stats,std::optional<size_t> ignoreSource)const{
    if(nodes_.empty())return true;
    struct Entry{uint32_t id;double near;};double near;
    if(stats)++stats->visitedNodes;
    if(!slab(nodes_[0].bounds,o,d,limit,near))return true;
    std::vector<Entry> stack{{0,near}};
    while(!stack.empty()){
        auto entry=stack.back();stack.pop_back();
        double cap=hit?std::min(limit,hit->distance+1e-10):limit;
        if(entry.near>cap)continue;
        const auto& n=nodes_[entry.id];
        if(n.count){
            for(uint32_t j=n.first;j<n.first+n.count;++j){
                size_t k=order_[j];if(ignoreSource&&triangles_[k].source==*ignoreSource)continue;if(stats)++stats->testedTriangles;
                RayHit h;h.triangle=k;
                // Use original query limit, not a moving/clamped hit distance.
                if(!intersect(triangles_[k],o,d,limit,h))continue;
                if(!hit||h.distance<hit->distance||(h.distance==hit->distance&&k<hit->triangle))hit=h;
            }
        }else{
            double a=0,b=0;if(stats)stats->visitedNodes+=2;
            bool l=slab(nodes_[n.left].bounds,o,d,cap,a),r=slab(nodes_[n.right].bounds,o,d,cap,b);
            if(l&&r){if(a<=b){stack.push_back({n.right,b});stack.push_back({n.left,a});}else{stack.push_back({n.left,a});stack.push_back({n.right,b});}}
            else if(l)stack.push_back({n.left,a});else if(r)stack.push_back({n.right,b});
        }
    }
    return true;
}
bool Bvh::raycast(const Vec3&o,const Vec3&dir,double limit,std::optional<RayHit>& hit,QueryStats* stats,std::optional<size_t> ignoreSource)const{
    hit.reset();if(stats)*stats={};
    if(!point(o)||!finite(dir)||!std::isfinite(limit)||limit<0||limit>maxRayDistance)return false;
    auto d=toD(dir);double len=length(d);if(len==0||!std::isfinite(len))return false;
    for(auto& v:d)v/=len;
    return cast(toD(o),d,limit,hit,stats,ignoreSource);
}
bool Bvh::segment(const Vec3&a,const Vec3&b,std::optional<RayHit>& hit,QueryStats* stats)const{
    hit.reset();if(stats)*stats={};if(!point(a)||!point(b))return false;
    auto d=sub(toD(b),toD(a));double len=length(d);if(len==0)return false;
    for(auto& v:d)v/=len;
    return cast(toD(a),d,len,hit,stats);
}
}
