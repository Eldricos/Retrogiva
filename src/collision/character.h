// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision/sweep.h"
namespace retrogiva::collision {
struct CharacterConfig {
    double radius=.3,height=1.8,skin=.002;
    double speed=3.5,gravity=9.81,terminalSpeed=30;
    double groundProbe=.035,groundNormalY=.7071067811865476;
    double recoveryLimit=.2;
    double stepHeight=.25,stepDown=.25; // metres; zero disables each feature
};
struct CharacterState {
    Vec3 feet{}; // bottom of physical capsule, not centre
    double verticalVelocity=0;
    bool grounded=false;
    Vec3 groundNormal{};
    std::optional<float> stepTreadY; // temporary rounded-edge support after validated step
};
struct CharacterInput {float x=0,z=0;}; // world-space desired horizontal direction, magnitude <=1 after clamping
struct CharacterReport {
    unsigned ticks=0,sweeps=0,contacts=0,steps=0,stepDowns=0;
    bool blocked=false,recovered=false,stuck=false,conservative=false;
};
constexpr double characterTick=1./120.;
bool valid(const CharacterConfig&);
Capsule body(const CharacterConfig&,const CharacterState&);
// One fixed simulation tick; invalid input or failed query leaves state unchanged.
// Stuck recovery is a valid result with no movement. No jumping or dynamic colliders.
bool tick(const Bvh&,const CharacterConfig&,CharacterState&,CharacterInput,CharacterReport* report=nullptr);
class CharacterController {
public:
    bool reset(const CharacterConfig&,const Vec3& feet);
    const CharacterState& state()const{return state_;}
    // Apply externally clearance-checked support translation; preserve clock and ground state.
    bool translateSupport(float dy);
    const CharacterConfig& config()const{return config_;}
    // Holds one input over supplied frame interval. Accepts [0,.25] seconds;
    // larger intervals invalid, not silently discarded. Max 30 ticks per call.
    bool advance(const Bvh&,CharacterInput,double seconds,CharacterReport* report=nullptr);
private:
    CharacterConfig config_;
    CharacterState state_;
    double remainder_=0;
};
}
