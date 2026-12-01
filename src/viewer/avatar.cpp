// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/avatar.h"
#include <algorithm>
#include <cmath>
#include <fstream>
namespace retrogiva::viewer {
using namespace reluva::gfx;
namespace {
bool fail(std::string& e,const char* msg){e=msg;return false;}
size_t clipFor(const AvatarAsset& a,Motion m){return m==Motion::walk?a.walk:m==Motion::air?a.air:a.idle;}
}
const char* motionName(Motion m){return m==Motion::walk?"Walk":m==Motion::air?"Air":"Idle";}
bool loadAvatar(const std::filesystem::path& path,AvatarAsset& out,std::string& error){
    out={};error.clear();AvatarAsset a;
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)return fail(error,"Cannot open character GLB");
    auto size=in.tellg();if(size<=0||size>64*1024*1024)return fail(error,"Invalid character GLB size");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return fail(error,"Character read failed");
    if(!assets::importSkinnedGlb(bytes,a.rig,error)||!assets::importGlbMaterials(bytes,a.surfaces,error))return false;
    // Initial character contract: one skinned mesh instance, no static props,
    // exact clip names, in-place metres, feet at origin, forward -Z.
    size_t instances=0;
    for(const auto& n:a.rig.nodes)if(n.mesh>=0){
        if(n.skin<0)return fail(error,"Unskinned character mesh unsupported");
        ++instances;
    }
    if(instances!=1)return fail(error,"Character requires exactly one skinned mesh node");
    for(Motion m:{Motion::idle,Motion::walk,Motion::air}){
        size_t id=0,count=0;
        for(size_t i=0;i<a.rig.clips.size();++i)if(a.rig.clips[i].name==motionName(m)){id=i;++count;}
        if(count!=1||a.rig.clips[id].duration<=0)return fail(error,"Character requires unique positive-duration Idle, Walk, Air clips");
        if(m==Motion::idle)a.idle=id;else if(m==Motion::walk)a.walk=id;else a.air=id;
    }
    for(const auto& mesh:a.rig.geometry.meshes)for(const auto& p:mesh.primitives){
        if(p.material< -1||(p.material>=0&&size_t(p.material)>=a.surfaces.materials.size()))return fail(error,"Invalid character material");
        const auto& mat=p.material<0?a.surfaces.fallback:a.surfaces.materials[size_t(p.material)];
        if(mat.lightmapTexture>=0||mat.value.surface!=material::SurfaceMode::opaque)return fail(error,"Character requires opaque non-lightmapped materials");
    }
    out=std::move(a);return true;
}
bool AvatarMotion::reset(const AvatarAsset& a,float yaw,std::string& error){
    if(!std::isfinite(yaw))return fail(error,"Invalid character yaw");
    if(!animation_.reset(a.rig,{a.idle,0,1,assets::Playback::loop},error))return false;
    asset_=&a;motion_=Motion::idle;yaw_=yaw;speed_=0;return true;
}
bool AvatarMotion::update(const collision::CharacterState& before,const collision::CharacterState& after,
                          const collision::CharacterReport& report,double dt,std::string& error){
    if(!asset_||!std::isfinite(dt)||dt<0||dt>.25)return fail(error,"Invalid avatar delta");
    float dx=after.feet[0]-before.feet[0],dz=after.feet[2]-before.feet[2];
    float distance=std::hypot(dx,dz);
    if(!std::isfinite(distance))return fail(error,"Invalid avatar displacement");
    float speed=speed_,yaw=yaw_;Motion target=motion_;
    // No simulation tick on high-refresh frames: retain last measured state.
    if(report.ticks){
        speed=float(distance/(report.ticks*collision::characterTick));
        if(report.stuck)speed=0;
        if(speed>.08f)yaw=std::atan2(dx,-dz);
        target=!after.grounded?Motion::air:speed>(motion_==Motion::walk?.08f:.16f)?Motion::walk:Motion::idle;
    }
    auto next=animation_;
    if(target!=motion_&&!next.transition({clipFor(*asset_,target),0,1,
        target==Motion::air?assets::Playback::clamp:assets::Playback::loop},.18,error))return false;
    if(!next.advance(dt,error))return false;
    animation_=std::move(next);motion_=target;yaw_=yaw;speed_=speed;return true;
}
Mat4 AvatarMotion::placement(const collision::Vec3& feet)const{
    Mat4 m=identity();float c=std::cos(yaw_),s=std::sin(yaw_);
    m[0]=c;m[2]=s;m[8]=-s;m[10]=c;
    for(int k=0;k<3;++k)m[12+k]=feet[k];return m;
}
void AvatarResources::clear(){
    for(auto& i:items_)r_.destroyMesh(i.instance.mesh);
    for(auto id:textures_)if(id)r_.destroyTexture(id);
    items_.clear();textures_.clear();
}
bool AvatarResources::upload(const AvatarAsset& a,std::string& error){
    clear();error.clear();
    auto bad=[&](std::string e){clear();error=std::move(e);return false;};
    textures_.resize(a.surfaces.textures.size());
    for(size_t i=0;i<textures_.size();++i){
        const auto& t=a.surfaces.textures[i];
        if(t.image<0||size_t(t.image)>=a.surfaces.images.size())return bad("Invalid avatar image");
        const auto& im=a.surfaces.images[size_t(t.image)];
        if(auto e=r_.createTexture(im.w,im.h,im.rgba.data(),t.sampler,textures_[i]))return bad(e.message);
        if(!textures_[i])return bad("Avatar texture upload failed");
    }
    for(size_t k=0;k<a.rig.nodes.size();++k){
        const auto& n=a.rig.nodes[k];if(n.mesh<0)continue;
        size_t mesh=size_t(n.mesh);const auto& primitives=a.rig.geometry.meshes[mesh].primitives;
        for(size_t p=0;p<primitives.size();++p){
            const auto& prim=primitives[p];Item item;item.node=k;
            if(!assets::bindMaterial(a.surfaces,prim.material,textures_,item.surface))return bad("Avatar material binding failed");
            if(item.surface.lighting==material::Lighting::vertexColor){item.surface.lighting=material::Lighting::directional;item.surface.direction={.4f,.8f,.4472136f};}
            auto e=r_.createSkinnedMesh(prim.vertices,prim.indices,a.rig.influences[mesh][p],
                a.rig.skins[size_t(n.skin)].joints.size(),item.instance.mesh);
            if(item.instance.mesh)items_.push_back(item);
            if(e||!item.instance.mesh)return bad(e?e.message:"Avatar mesh upload failed");
            items_.back().instance.indexCount=uint32_t(prim.indices.size());
        }
    }
    if(items_.empty())return bad("Avatar has no primitives");
    return true;
}
bool AvatarResources::update(const AvatarAsset& a,const AvatarMotion& motion,const collision::Vec3& feet,std::string& error){
    return updatePose(a,motion.animation(),motion.placement(feet),feet,error);
}
bool AvatarResources::updatePose(const AvatarAsset& a,const assets::AnimationPlayer& motion,const Mat4& model,const collision::Vec3& feet,std::string& error){
    assets::EvaluatedPose pose;
    if(!assets::evaluatePose(a.rig,motion.pose(),pose,error))return false;
    assets::JointPalette palette;
    size_t last=size_t(-1);
    for(auto& i:items_){
        if(i.node!=last){if(!assets::buildJointPalette(a.rig,pose,i.node,palette,error))return false;last=i.node;}
        if(auto e=r_.setJointPalette(i.instance.mesh,palette.matrices)){error=e.message;return false;}
        i.instance.model=multiply(model,pose.world[i.node]);i.instance.center=feet;
        // Deformed winding may vary across a primitive; diagnostic avatar is double-sided.
        i.instance.mirrored=false;
    }
    return true;
}
std::vector<DrawCall> AvatarResources::draws(float seconds,const material::Fog& fog,bool cull)const{
    std::vector<DrawCall> out;
    for(const auto& i:items_){
        auto m=i.surface;if(!cull)m.doubleSided=true;
        auto p=material::passes(m,i.instance,seconds,fog);out.insert(out.end(),p.begin(),p.end());
    }
    return out;
}
}
