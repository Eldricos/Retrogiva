// SPDX-License-Identifier: GPL-3.0-or-later
#include "collision/sweep.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::collision {
namespace {
using D=std::array<double,3>;
constexpr double tolerance=1e-6,maxCoord=1e6,maxRadius=1000.;
constexpr unsigned maxIterations=96;
D d(const Vec3& a){return {a[0],a[1],a[2]};}
Vec3 f(const D& a){return {float(a[0]),float(a[1]),float(a[2])};}
D add(D a,D b){for(int i=0;i<3;++i)a[i]+=b[i];return a;}
D sub(D a,D b){for(int i=0;i<3;++i)a[i]-=b[i];return a;}
D mul(D a,double k){for(auto& v:a)v*=k;return a;}
double dot(D a,D b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
D cross(D a,D b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
bool validPoint(D p){for(double x:p)if(!std::isfinite(x)||std::abs(x)>maxCoord)return false;return true;}
bool valid(const Capsule& c,D v){
    return validPoint(d(c.a))&&validPoint(d(c.b))&&validPoint(add(d(c.a),v))&&validPoint(add(d(c.b),v))&&
           std::isfinite(c.radius)&&c.radius>=1e-5&&c.radius<=maxRadius;
}
D closestSegment(D p,D a,D b){
    D v=sub(b,a);double vv=dot(v,v);return vv==0?a:add(a,mul(v,std::clamp(dot(sub(p,a),v)/vv,0.,1.)));
}
struct Pair {D axis{},surface{};double squared=std::numeric_limits<double>::infinity();};
void consider(Pair& p,D a,D b){D v=sub(a,b);double q=dot(v,v);if(q<p.squared)p={a,b,q};}
bool inside(D p,D a,D b,D c,D n){
    return dot(cross(sub(b,a),sub(p,a)),n)>=0&&dot(cross(sub(c,b),sub(p,b)),n)>=0&&dot(cross(sub(a,c),sub(p,c)),n)>=0;
}
D closestTriangle(D p,D a,D b,D c){
    D n=cross(sub(b,a),sub(c,a));D q=sub(p,mul(n,dot(sub(p,a),n)/dot(n,n)));
    if(inside(q,a,b,c,n))return q;
    Pair best;consider(best,p,closestSegment(p,a,b));consider(best,p,closestSegment(p,b,c));consider(best,p,closestSegment(p,c,a));return best.surface;
}
// Closed segment pair: boundary minima plus interior stationary point.
void edges(Pair& best,D a,D b,D c,D e){
    consider(best,a,closestSegment(a,c,e));consider(best,b,closestSegment(b,c,e));
    consider(best,closestSegment(c,a,b),c);consider(best,closestSegment(e,a,b),e);
    D u=sub(b,a),v=sub(e,c),w=sub(a,c),n=cross(u,v);double nn=dot(n,n);
    if(nn==0)return;
    double s=dot(cross(v,w),n)/nn,t=dot(cross(u,w),n)/nn;
    if(s>=0&&s<=1&&t>=0&&t<=1)consider(best,add(a,mul(u,s)),add(c,mul(v,t)));
}
Pair closest(D a,D b,const Triangle& tr){
    D x=d(tr.vertices[0]),y=d(tr.vertices[1]),z=d(tr.vertices[2]);
    D n=cross(sub(y,x),sub(z,x));double da=dot(sub(a,x),n),db=dot(sub(b,x),n);
    if(((da<=0&&db>=0)||(da>=0&&db<=0))&&da!=db){
        D p=add(a,mul(sub(b,a),da/(da-db)));if(inside(p,x,y,z,n))return {p,p,0};
    }
    Pair best;consider(best,a,closestTriangle(a,x,y,z));consider(best,b,closestTriangle(b,x,y,z));
    edges(best,a,b,x,y);edges(best,a,b,y,z);edges(best,a,b,z,x);return best;
}
D direction(const Pair& p,const Triangle& tr,D a,D b,D motion){
    double distance=std::sqrt(p.squared);
    if(distance>1e-12)return mul(sub(p.axis,p.surface),1/distance);
    // Axis intersects face: stable fallback, not a minimum translation vector.
    D n=d(tr.normal);double side=dot(sub(mul(add(a,b),.5),d(tr.vertices[0])),n);
    if(side<0||(side==0&&dot(n,motion)>0))n=mul(n,-1);
    return n;
}
Contact makeContact(const Pair& p,const Triangle& tr,size_t id,D n,double r){
    Contact c;c.triangle=id;c.source=tr.source;c.point=f(p.surface);c.axisPoint=f(p.axis);c.normal=f(n);c.separation=std::sqrt(p.squared)-r;return c;
}
Bounds sweptBounds(const Capsule& c,D v){
    Bounds b;D a=d(c.a),z=d(c.b),aa=add(a,v),zz=add(z,v);
    for(int i=0;i<3;++i){
        double lo=std::min({a[i],z[i],aa[i],zz[i]})-c.radius-tolerance;
        double hi=std::max({a[i],z[i],aa[i],zz[i]})+c.radius+tolerance;
        b.minimum[i]=std::nextafter(float(lo),-std::numeric_limits<float>::infinity());
        b.maximum[i]=std::nextafter(float(hi),std::numeric_limits<float>::infinity());
    }return b;
}
std::optional<SweepHit> sweepOne(const Triangle& tr,size_t id,const Capsule& c,D motion,double cap,size_t& iterations){
    D a=d(c.a),b=d(c.b);double t=0;
    for(unsigned i=0;i<maxIterations;++i){
        ++iterations;D aa=add(a,mul(motion,t)),bb=add(b,mul(motion,t));auto p=closest(aa,bb,tr);
        double gap=std::sqrt(p.squared)-c.radius;D n=direction(p,tr,aa,bb,motion);
        double closing=-dot(n,motion);
        auto hit=[&](bool conservative){
            SweepHit h;static_cast<Contact&>(h)=makeContact(p,tr,id,n,c.radius);
            h.fraction=t;h.initialOverlap=t==0&&gap< -tolerance;h.conservative=conservative;return h;
        };
        if(gap< -tolerance&&t==0)return hit(false);
        if(gap<=tolerance){
            if(t==0&&closing<=1e-12)return std::nullopt;
            return hit(gap>0);
        }
        if(closing<=0)return std::nullopt;
        // Supporting-plane lower bound on time of impact.
        double next=t+gap/closing;
        if(next>cap)return std::nullopt;
        if(next<=t||i+1==maxIterations)return hit(true);
        t=next;
    }
    return std::nullopt;
}
bool earlier(const SweepHit& a,const SweepHit& b){
    if(a.fraction!=b.fraction)return a.fraction<b.fraction;
    if(a.initialOverlap!=b.initialOverlap)return a.initialOverlap;
    if(a.initialOverlap&&a.separation!=b.separation)return a.separation<b.separation;
    return a.triangle<b.triangle;
}
}
bool contacts(const Bvh& tree,const Capsule& c,std::vector<Contact>& out,SweepStats* stats){
    out.clear();if(stats)*stats={};if(!valid(c,{}))return false;
    std::vector<size_t> ids;SweepStats s;
    if(!tree.overlap(sweptBounds(c,{}),ids,&s.broadPhase))return false;
    s.candidates=ids.size();
    for(auto id:ids){
        const auto& tr=*tree.triangle(id);auto p=closest(d(c.a),d(c.b),tr);++s.iterations;
        if(std::sqrt(p.squared)<=c.radius+tolerance)
            out.push_back(makeContact(p,tr,id,direction(p,tr,d(c.a),d(c.b),{}),c.radius));
    }
    if(stats)*stats=s;return true;
}
bool sweep(const Bvh& tree,const Capsule& c,const Vec3& displacement,std::optional<SweepHit>& out,SweepStats* stats){
    out.reset();if(stats)*stats={};D motion=d(displacement);if(!valid(c,motion))return false;
    std::vector<size_t> ids;SweepStats s;
    if(!tree.overlap(sweptBounds(c,motion),ids,&s.broadPhase))return false;
    s.candidates=ids.size();
    for(auto id:ids){
        auto h=sweepOne(*tree.triangle(id),id,c,motion,out?out->fraction:1.,s.iterations);
        if(h&&(!out||earlier(*h,*out)))out=h;
    }
    if(stats)*stats=s;return true;
}
}
