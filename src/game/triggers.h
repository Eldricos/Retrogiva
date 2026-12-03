// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/doors.h"
namespace retrogiva::game {
struct TriggerState {
    EntityId entity,target;
    collision::Bounds bounds;
    assets::TriggerMode mode=assets::TriggerMode::enter;
    assets::TriggerAction action=assets::TriggerAction::open;
    bool inside=false,fired=false;
};
struct TriggerEvent {
    EntityId source,target;
    bool entering=false;
    assets::TriggerAction action=assets::TriggerAction::open;
    DoorResult result=DoorResult::ignored;
};
// Player feet sample, world AABB of authored box. Source-order edge events.
// Hold sends action on enter and inverse on exit, not continuous ownership.
class Triggers {
public:
    bool initialize(const assets::StaticScene&,const EntityScene&,std::string&);
    bool update(const Registry&,const Position& feet,Doors&,std::vector<TriggerEvent>&);
    void reset();
    bool restore(const std::vector<TriggerState>&);
    const std::vector<TriggerState>& states()const{return states_;}
private:
    std::vector<TriggerState> states_;
};
const char* triggerResult(DoorResult);
}
