// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/animation_player.h"
#include "collision/character.h"
#include "graphics/material.h"
#include <filesystem>
namespace retrogiva::viewer {
enum class Motion { idle,walk,air };
const char* motionName(Motion);
struct AvatarAsset {
    assets::SkinnedAsset rig;
    assets::MaterialAssets surfaces;
    size_t idle=0,walk=0,air=0;
};
bool loadAvatar(const std::filesystem::path&,AvatarAsset&,std::string&);
class AvatarMotion {
public:
    bool reset(const AvatarAsset&,float yaw,std::string&);
    bool update(const collision::CharacterState& before,const collision::CharacterState& after,
                const collision::CharacterReport&,double dt,std::string&);
    const assets::AnimationPlayer& animation()const{return animation_;}
    Motion motion()const{return motion_;}
    float yaw()const{return yaw_;}
    float speed()const{return speed_;}
    reluva::gfx::Mat4 placement(const collision::Vec3& feet)const;
private:
    const AvatarAsset* asset_=nullptr;
    assets::AnimationPlayer animation_;
    Motion motion_=Motion::idle;
    float yaw_=0,speed_=0;
};
class AvatarResources {
public:
    explicit AvatarResources(reluva::gfx::Renderer3D& r):r_(r){}
    ~AvatarResources(){clear();}
    AvatarResources(const AvatarResources&)=delete;
    AvatarResources& operator=(const AvatarResources&)=delete;
    bool upload(const AvatarAsset&,std::string&);
    bool update(const AvatarAsset&,const AvatarMotion&,const collision::Vec3&,std::string&);
    bool updatePose(const AvatarAsset&,const assets::AnimationPlayer&,const reluva::gfx::Mat4&,const collision::Vec3&,std::string&);
    std::vector<reluva::gfx::DrawCall> draws(float seconds,const material::Fog&,bool cull)const;
    void clear();
private:
    struct Item {size_t node=0;material::Instance instance;material::Material surface;};
    reluva::gfx::Renderer3D& r_;
    std::vector<Item> items_;
    std::vector<reluva::gfx::TextureId> textures_;
};
}
