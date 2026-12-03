// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "viewer/avatar.h"
namespace retrogiva::viewer {
enum class EnemyMotionState { idle,walk,hit,death,attack };
const char* enemyMotionName(EnemyMotionState);
struct EnemyAsset {
    AvatarAsset avatar;
    size_t hit=0,death=0;
    std::optional<size_t> attack;
};
bool loadEnemy(const std::filesystem::path&,EnemyAsset&,std::string&);
class EnemyMotion {
public:
    bool reset(const EnemyAsset&,double phase,std::string&);
    bool restoreDefeated(const EnemyAsset&,std::string&);
    bool update(bool dead,bool hit,bool walking,double dt,std::string&,double attackTime=-1);
    const assets::AnimationPlayer& animation()const{return animation_;}
    EnemyMotionState state()const{return state_;}
private:
    const EnemyAsset* asset_=nullptr;
    assets::AnimationPlayer animation_;
    EnemyMotionState state_=EnemyMotionState::idle;
};
}
