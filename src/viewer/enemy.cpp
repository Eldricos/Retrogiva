// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/enemy.h"
#include <cmath>
namespace retrogiva::viewer {
const char* enemyMotionName(EnemyMotionState s){
    switch(s){case EnemyMotionState::walk:return "Walk";case EnemyMotionState::hit:return "Hit";case EnemyMotionState::death:return "Death";case EnemyMotionState::attack:return "Attack";default:return "Idle";}
}
bool loadEnemy(const std::filesystem::path& path,EnemyAsset& out,std::string& error){
    EnemyAsset next;if(!loadAvatar(path,next.avatar,error))return false;
    for(auto state:{EnemyMotionState::hit,EnemyMotionState::death}){
        size_t n=0,id=0;
        for(size_t i=0;i<next.avatar.rig.clips.size();++i)if(next.avatar.rig.clips[i].name==enemyMotionName(state)){++n;id=i;}
        if(n!=1||next.avatar.rig.clips[id].duration<=0){error="Enemy requires unique Hit and Death clips";return false;}
        if(state==EnemyMotionState::hit)next.hit=id;else next.death=id;
    }
    for(size_t i=0;i<next.avatar.rig.clips.size();++i)if(next.avatar.rig.clips[i].name=="Attack"){
        const double duration=next.avatar.rig.clips[i].duration;
        if(next.attack||!std::isfinite(duration)||duration<=0){error="Invalid Attack clip: duplicate or nonpositive/nonfinite duration";return false;}
        // Exporters may include the first frame interval in clip duration.
        // The logical attack clock is normalized to the imported clip length.
        next.attack=i;
    }
    out=std::move(next);return true;
}
bool EnemyMotion::reset(const EnemyAsset& a,double phase,std::string& error){
    if(!std::isfinite(phase)||phase<0||phase>1){error="Invalid idle phase";return false;}
    if(!animation_.reset(a.avatar.rig,{a.avatar.idle,phase*a.avatar.rig.clips[a.avatar.idle].duration,1,assets::Playback::loop},error))return false;
    asset_=&a;state_=EnemyMotionState::idle;return true;
}
bool EnemyMotion::restoreDefeated(const EnemyAsset& a,std::string& error){
    if(a.death>=a.avatar.rig.clips.size()){error="Invalid death clip";return false;}
    if(!animation_.reset(a.avatar.rig,{a.death,a.avatar.rig.clips[a.death].duration,1,assets::Playback::clamp},error))return false;
    asset_=&a;state_=EnemyMotionState::death;return true;
}
bool EnemyMotion::update(bool dead,bool hit,bool walking,double dt,std::string& error,double attackTime){
    if(!asset_||!std::isfinite(dt)||dt<0||dt>.25){error="Invalid enemy update";return false;}
    auto next=animation_;auto state=state_;
    auto change=[&](EnemyMotionState s,size_t clip,assets::Playback mode){
        if(!next.transition({clip,0,1,mode},.10,error))return false;
        state=s;return true;
    };
    if(dead||state==EnemyMotionState::death){
        if(state!=EnemyMotionState::death&&!change(EnemyMotionState::death,asset_->death,assets::Playback::clamp))return false;
    }else if(hit){
        // Restart even on consecutive hit events.
        if(state==EnemyMotionState::hit){
            if(!next.reset(asset_->avatar.rig,{asset_->hit,0,1,assets::Playback::clamp},error))return false;
        }else if(!change(EnemyMotionState::hit,asset_->hit,assets::Playback::clamp))return false;
    }else if(attackTime>=0&&asset_->attack){
        const double duration=asset_->avatar.rig.clips[*asset_->attack].duration;
        if(!std::isfinite(attackTime)||attackTime>1.){error="Invalid logical attack time";return false;}
        if(!next.reset(asset_->avatar.rig,{*asset_->attack,attackTime*duration,1,assets::Playback::clamp},error))return false;
        animation_=std::move(next);state_=EnemyMotionState::attack;return true;
    }else if(state!=EnemyMotionState::hit||next.playback().time>=asset_->avatar.rig.clips[asset_->hit].duration){
        auto desired=walking?EnemyMotionState::walk:EnemyMotionState::idle;
        if(state!=desired&&!change(desired,walking?asset_->avatar.walk:asset_->avatar.idle,assets::Playback::loop))return false;
    }
    if(!next.advance(dt,error))return false;
    animation_=std::move(next);state_=state;return true;
}
}
