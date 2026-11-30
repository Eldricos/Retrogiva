// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/skinned_glb.h"
#include <algorithm>
#include <cmath>
#include <limits>
namespace retrogiva::assets {
namespace {
using reluva::gfx::Mat4;
bool affine(const Mat4& m){
    return std::all_of(m.begin(),m.end(),[](float x){return std::isfinite(x);})&&
        m[3]==0&&m[7]==0&&m[11]==0&&m[15]==1;
}
bool store(double x,float& out){
    if(!std::isfinite(x)||std::abs(x)>std::numeric_limits<float>::max())return false;
    out=float(x);return true;
}
bool inverse(const Mat4& m,Mat4& out){
    if(!affine(m))return false;
    double a=m[0],b=m[4],c=m[8],d=m[1],e=m[5],f=m[9],g=m[2],h=m[6],i=m[10];
    const double adj[]={e*i-f*h,f*g-d*i,d*h-e*g,
                        c*h-b*i,a*i-c*g,b*g-a*h,
                        b*f-c*e,c*d-a*f,a*e-b*d};
    const double det=a*adj[0]+b*adj[1]+c*adj[2];
    if(!std::isfinite(det)||det==0)return false;
    Mat4 next=reluva::gfx::identity();
    for(int col=0;col<3;++col)for(int row=0;row<3;++row)
        if(!store(adj[col*3+row]/det,next[col*4+row]))return false;
    for(int row=0;row<3;++row){
        double v=0;
        for(int col=0;col<3;++col)v-=double(next[col*4+row])*m[12+col];
        if(!store(v,next[12+row]))return false;
    }
    out=next;return true;
}
bool product(const Mat4& a,const Mat4& b,Mat4& out){
    Mat4 m{};
    for(int col=0;col<4;++col)for(int row=0;row<4;++row){
        double v=0;for(int k=0;k<4;++k)v+=double(a[k*4+row])*b[col*4+k];
        if(!store(v,m[col*4+row]))return false;
    }
    if(!affine(m))return false;
    out=m;return true;
}
bool compose(const LocalPose& p,Mat4& out){
    if(p.matrixAuthored){out=p.matrix;return affine(out);}
    double n=0;
    for(float x:p.rotation)n+=double(x)*x;
    if(!std::isfinite(n)||std::abs(n-1)>.002)return false;
    double inv=1/std::sqrt(n),x=p.rotation[0]*inv,y=p.rotation[1]*inv,z=p.rotation[2]*inv,w=p.rotation[3]*inv;
    const double r[]={1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w),
                      2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w),
                      2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)};
    out=reluva::gfx::identity();
    for(int col=0;col<3;++col){
        if(!std::isfinite(p.scale[col])||p.scale[col]==0||!std::isfinite(p.translation[col]))return false;
        out[12+col]=p.translation[col];
        for(int row=0;row<3;++row)if(!store(r[col*3+row]*p.scale[col],out[col*4+row]))return false;
    }
    return true;
}
}
void defaultLocalPose(const SkinnedAsset& asset,std::vector<LocalPose>& out){
    out.clear();out.reserve(asset.nodes.size());
    for(const auto& n:asset.nodes)out.push_back({n.translation,n.scale,n.rotation,n.local,n.matrixAuthored});
}
bool evaluatePose(const SkinnedAsset& asset,std::span<const LocalPose> pose,EvaluatedPose& out,std::string& error){
    out={};error.clear();auto fail=[&](const char* m){error=m;return false;};
    size_t count=asset.nodes.size();
    if(pose.size()!=count||asset.parentFirst.size()!=count)return fail("Pose or hierarchy size mismatch");
    EvaluatedPose next;next.local.resize(count);next.world.resize(count);
    std::vector<bool> seen(count,false);
    for(size_t k:asset.parentFirst){
        if(k>=count||seen[k])return fail("Invalid hierarchy order");
        const auto& n=asset.nodes[k];
        if(n.parent< -1||(n.parent>=0&&(size_t(n.parent)>=count||!seen[size_t(n.parent)])))return fail("Invalid parent order");
        if(pose[k].matrixAuthored!=n.matrixAuthored||!compose(pose[k],next.local[k]))return fail("Invalid local pose");
        if(n.parent<0)next.world[k]=next.local[k];
        else if(!product(next.world[size_t(n.parent)],next.local[k],next.world[k]))return fail("Invalid world transform");
        Mat4 unused;
        if(!inverse(next.world[k],unused))return fail("Singular or unrepresentable world inverse");
        seen[k]=true;
    }
    out=std::move(next);return true;
}
bool buildJointPalette(const SkinnedAsset& asset,const EvaluatedPose& pose,size_t meshNode,
                       JointPalette& out,std::string& error){
    out={};error.clear();auto fail=[&](const char* m){error=m;return false;};
    if(meshNode>=asset.nodes.size()||pose.world.size()!=asset.nodes.size())return fail("Invalid mesh node or pose");
    const auto& n=asset.nodes[meshNode];
    if(n.mesh<0||size_t(n.mesh)>=asset.geometry.meshes.size()||n.skin<0||size_t(n.skin)>=asset.skins.size())return fail("Node has no valid skin binding");
    const auto& skin=asset.skins[size_t(n.skin)];
    if(skin.joints.empty()||skin.joints.size()>256||skin.joints.size()!=skin.inverseBind.size())return fail("Invalid palette size");
    Mat4 invMesh;
    if(!inverse(pose.world[meshNode],invMesh))return fail("Invalid mesh world inverse");
    JointPalette next;next.meshNode=meshNode;next.skin=size_t(n.skin);
    next.matrices.reserve(skin.joints.size());
    for(size_t j=0;j<skin.joints.size();++j){
        size_t k=skin.joints[j];Mat4 a,b,unused;
        if(k>=pose.world.size()||!inverse(pose.world[k],unused)||!inverse(skin.inverseBind[j],unused)||
           !product(invMesh,pose.world[k],a)||!product(a,skin.inverseBind[j],b)||!inverse(b,unused))
            return fail("Invalid joint transform");
        next.matrices.push_back(b);
    }
    out=std::move(next);return true;
}
}
