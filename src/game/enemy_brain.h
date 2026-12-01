// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/health.h"
#include "navigation/follower.h"
namespace retrogiva::game {
enum class BrainState { idle, pursuing, searching, returning, attack, blocked, dead };
const char* brainName(BrainState);
struct BrainReport {bool visible=false,attacked=false;HealthEvent damage;};
class EnemyBrain {
public:
    bool reset(const Registry&,EntityId,const Position& home);
    bool advance(Registry&,Health&,EntityId player,const navigation::NavMesh&,const collision::Bvh&,double dt,BrainReport&);
    BrainState state()const{return state_;}
    const navigation::RouteFollower& follower()const{return follower_;}
    float yaw()const{return yaw_;}
private:
    const Registry* owner_=nullptr;
    EntityId id_;
    Position home_{},lastSeen_{};
    navigation::RouteFollower follower_;
    BrainState state_=BrainState::idle;
    double cooldown_=0,memory_=0,replan_=0;
    float yaw_=3.14159265f;
};
}
