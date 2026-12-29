// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
#include <limits>
namespace retrogiva::material {
using namespace reluva::gfx;
struct ScreenBounds {
    double left=0,right=0,bottom=0,top=0;
    bool valid=false;
};
struct ScheduleStats {
    uint64_t eligibleGroups=0,groupedGroups=0,batches=0,groupedDraws=0;
};
// Conservative interval enclosure of the two separate shader matrix
// products, with a floating point error allowance at each product.
// Only static undeformed geometry with an affine model may use this.
// Near/far-plane intersections and numerically uncertain bounds are barriers.
inline ScreenBounds projectBounds(const Vec3& lo,const Vec3& hi,const Mat4& model,
    const Mat4& vp,int width,int height) noexcept {
    if(width<=0||height<=0||model[3]!=0||model[7]!=0||model[11]!=0||model[15]!=1)return {};
    struct Interval {double lo,hi;};
    std::array<Interval,4> p{};
    for(size_t k=0;k<3;++k){
        if(!std::isfinite(lo[k])||!std::isfinite(hi[k])||lo[k]>hi[k])return {};
        p[k]={lo[k],hi[k]};
    }
    p[3]={1,1};
    auto transform=[](const Mat4& m,const std::array<Interval,4>& in,std::array<Interval,4>& out){
        for(size_t r=0;r<4;++r){
            double lower=0,upper=0,scale=0;
            for(size_t c=0;c<4;++c){
                const double a=double(m[c*4+r])*in[c].lo,b=double(m[c*4+r])*in[c].hi;
                if(!std::isfinite(a)||!std::isfinite(b))return false;
                lower+=std::min(a,b);upper+=std::max(a,b);scale+=std::max(std::abs(a),std::abs(b));
            }
            // Generous allowance for float multiply/add (including FMA and
            // differing evaluation order); reject extreme magnitude.
            if(!std::isfinite(scale)||scale>1e20)return false;
            const double e=32*std::numeric_limits<float>::epsilon()*std::max(1.,scale);
            out[r]={lower-e,upper+e};
        }
        return true;
    };
    std::array<Interval,4> world{},clip{};
    if(!transform(model,p,world)||!transform(vp,world,clip))return {};
    if(clip[3].lo<=.0001||clip[2].lo<=0||clip[2].hi>=clip[3].lo)return {};
    auto divide=[&](Interval v){
        const std::array<double,4> q{v.lo/clip[3].lo,v.lo/clip[3].hi,v.hi/clip[3].lo,v.hi/clip[3].hi};
        return Interval{*std::min_element(q.begin(),q.end()),*std::max_element(q.begin(),q.end())};
    };
    const auto x=divide(clip[0]),y=divide(clip[1]);
    if(std::max({std::abs(x.lo),std::abs(x.hi),std::abs(y.lo),std::abs(y.hi)})>4)return {};
    // Four pixels of guard band per side, for raster/sample precision.
    const double gx=8./width,gy=8./height;
    return {x.lo-gx,x.hi+gx,y.lo-gy,y.hi+gy,true};
}
inline bool separated(const ScreenBounds& a,const ScreenBounds& b) noexcept {
    return a.valid&&b.valid&&(a.right<b.left||b.right<a.left||a.top<b.bottom||b.top<a.bottom);
}
}
