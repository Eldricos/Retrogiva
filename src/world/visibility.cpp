// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/visibility.h"
#include <algorithm>
#include <cmath>
#include <deque>
namespace retrogiva::world {
namespace {
using namespace reluva::gfx;
using Clip=std::array<double,4>;
struct Rect {double left=-1,bottom=-1,right=1,top=1;};
bool finite(const Mat4 &m){for(float v:m)if(!std::isfinite(v))return false;return true;}
Clip project(const Mat4 &m,const Vec3 &p){
    Clip c{};for(int i=0;i<4;++i)c[i]=double(m[i])*p[0]+double(m[4+i])*p[1]+double(m[8+i])*p[2]+m[12+i];return c;
}
bool finiteClip(const Clip &c){for(double v:c)if(!std::isfinite(v))return false;return true;}
// Clip-space half spaces, z in [0,w] (Reluva SDL GPU convention).
double plane(const Clip &c,int i){
    switch(i){case 0:return c[3]+c[0];case 1:return c[3]-c[0];case 2:return c[3]+c[1];case 3:return c[3]-c[1];case 4:return c[2];default:return c[3]-c[2];}
}
double eps(const Clip &c){return 1e-6*std::max({1.,std::abs(c[0]),std::abs(c[1]),std::abs(c[2]),std::abs(c[3])});}
bool excluded(const std::vector<Clip> &points,int planeCount){
    for(int i=0;i<planeCount;++i){
        bool all=true;for(const auto &p:points)if(plane(p,i)>=-eps(p)){all=false;break;}
        if(all)return true;
    }return false;
}
bool intersect(Rect a,Rect b,Rect &out){
    out={std::max(a.left,b.left),std::max(a.bottom,b.bottom),std::min(a.right,b.right),std::min(a.top,b.top)};
    return out.left<=out.right&&out.bottom<=out.top;
}
bool expand(Rect &a,Rect b){
    Rect old=a;a={std::min(a.left,b.left),std::min(a.bottom,b.bottom),std::max(a.right,b.right),std::max(a.top,b.top)};
    return a.left!=old.left||a.bottom!=old.bottom||a.right!=old.right||a.top!=old.top;
}
enum class Projection {outside,bounded,uncertain};
Projection aperture(const Portal &p,const Mat4 &m,const Vec3 &eye,Rect &out){
    if(p.polygon.size()<3||p.polygon.size()>64)return Projection::uncertain;
    double distance=-p.distance;for(int i=0;i<3;++i)distance+=p.normal[i]*eye[i];
    // Camera on/near portal: no narrowing, including when eye lies on plane.
    if(!std::isfinite(distance)||std::abs(distance)<=.02)return Projection::uncertain;
    std::vector<Clip> points;points.reserve(p.polygon.size());
    for(const auto &v:p.polygon){auto c=project(m,v);if(!finiteClip(c))return Projection::uncertain;points.push_back(c);}
    // Do NOT use the near or far plane for portal rejection: geometry beyond
    // an opening can still be inside the render frustum. Behind-eye / near
    // crossing is treated as uncertain unless all points are outside a side.
    if(excluded(points,4))return Projection::outside;
    for(const auto &c:points)if(c[3]<=eps(c)||c[2]<=eps(c))return Projection::uncertain;
    out={1,1,-1,-1};
    for(const auto &c:points){
        double x=c[0]/c[3],y=c[1]/c[3];
        if(!std::isfinite(x)||!std::isfinite(y))return Projection::uncertain;
        out.left=std::min(out.left,x);out.right=std::max(out.right,x);
        out.bottom=std::min(out.bottom,y);out.top=std::max(out.top,y);
    }
    constexpr double pad=.0001;
    out.left-=pad;out.bottom-=pad;out.right+=pad;out.top+=pad;
    Rect clipped;if(!intersect(out,{},clipped))return Projection::outside;
    out=clipped;return Projection::bounded;
}
}
bool Visibility::includes(RoomId id)const{return unrestricted||id==noRoom||std::binary_search(rooms.begin(),rooms.end(),id);}
bool intersectsFrustum(const reluva::gfx::Mat4 &m,const reluva::gfx::Vec3 &lo,const reluva::gfx::Vec3 &hi){
    if(!finite(m))return true;
    for(int i=0;i<3;++i)if(!std::isfinite(lo[i])||!std::isfinite(hi[i])||lo[i]>hi[i])return true;
    std::vector<Clip> p;p.reserve(8);
    for(unsigned k=0;k<8;++k){Vec3 v{};for(int i=0;i<3;++i)v[i]=(k&(1u<<i))?hi[i]:lo[i];
        auto c=project(m,v);if(!finiteClip(c))return true;p.push_back(c);}
    return !excluded(p,6);
}
PreparedFrustum::PreparedFrustum(const reluva::gfx::Mat4& m):valid_(finite(m)){
    for(size_t i=0;i<matrix_.size();++i)matrix_[i]=m[i];
}
bool PreparedFrustum::intersects(const reluva::gfx::Vec3& lo,const reluva::gfx::Vec3& hi)const{
    if(!valid_)return true;
    for(int i=0;i<3;++i)if(!std::isfinite(lo[i])||!std::isfinite(hi[i])||lo[i]>hi[i])return true;
    // A box is excluded only if every corner is outside the same plane.
    // Accumulate the common outside-plane bits; no heap allocation and
    // compute the original scale-dependent epsilon only once per corner.
    // Finite float inputs multiplied in double cannot overflow double.
    unsigned common=63;
    for(unsigned k=0;k<8;++k){
        Vec3 v{};for(int i=0;i<3;++i)v[i]=(k&(1u<<i))?hi[i]:lo[i];
        Clip c{};
        for(int i=0;i<4;++i)c[i]=matrix_[i]*v[0]+matrix_[4+i]*v[1]+matrix_[8+i]*v[2]+matrix_[12+i];
        const double threshold=-eps(c);
        for(int i=0;i<6;++i)if((common&(1u<<i))&&plane(c,i)>=threshold)common&=~(1u<<i);
        if(!common)return true;
    }
    return false;
}
Visibility visibleRooms(const IndoorWorld &w,RoomId current,const reluva::gfx::Vec3 &eye,const reluva::gfx::Mat4 &m,size_t budget){
    Visibility result;
    auto fallback=[&]{result.unrestricted=true;result.rooms.clear();for(const auto &r:w.rooms)result.rooms.push_back(r.id);return result;};
    if(!w.find(current)||!finite(m)||!budget)return fallback();
    for(float v:eye)if(!std::isfinite(v))return fallback();
    // Hysteresis may retain a room after leaving it; overlap may mean that
    // another room is directly visible without traversing its portal.
    if(!w.find(current)->boundary.contains(eye))return fallback();
    for(const auto &r:w.rooms)if(r.id!=current&&r.boundary.contains(eye))return fallback();
    // Degenerate VP input must not drive rejection.
    double norm=0;for(float x:m)norm+=std::abs(double(x));if(norm==0)return fallback();
    std::vector<Rect> rects(w.rooms.size()+1);
    std::vector<bool> seen(w.rooms.size()+1,false),queued(w.rooms.size()+1,false);
    std::vector<Rect> apertures(w.portals.size()+1);
    std::vector<Projection> projection(w.portals.size()+1,Projection::uncertain);
    for(const auto &p:w.portals){
        if(!p.id||p.id>w.portals.size())return fallback();
        if(p.open)projection[p.id]=aperture(p,m,eye,apertures[p.id]);
    }
    std::deque<RoomId> queue{current};seen[current]=queued[current]=true;
    while(!queue.empty()){
        auto id=queue.front();queue.pop_front();queued[id]=false;
        const auto *r=w.find(id);if(!r)return fallback();
        for(auto pid:r->portals){
            if(++result.traversals>budget)return fallback();
            const auto *p=w.portal(pid);if(!p)return fallback();
            if(!p->open||projection[pid]==Projection::outside)continue;
            auto dest=p->other(id);if(!w.find(dest))return fallback();
            Rect candidate=rects[id];
            if(projection[pid]==Projection::bounded&&!intersect(candidate,apertures[pid],candidate))continue;
            bool changed=!seen[dest];
            if(changed){rects[dest]=candidate;seen[dest]=true;}else changed=expand(rects[dest],candidate);
            if(changed&&!queued[dest]){queue.push_back(dest);queued[dest]=true;}
        }
    }
    result.unrestricted=false;
    for(const auto &r:w.rooms)if(seen[r.id])result.rooms.push_back(r.id);
    return result;
}
}
