// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/interaction.h"
#include "collision/character.h"
namespace retrogiva::game {
enum class DoorResult { ignored,locked,opening,closing,ascending,descending };
struct DoorState {
    EntityId entity;
    size_t node=0,source=0;
    Position travel{};
    double fraction=0;
    bool openRequested=false,blocked=false,locked=false,elevator=false;
    bool carrying=false,initiallyLocked=false;
};
class Doors {
public:
    // Initial policy: vertical sliding, travel = world height + .15m,
    // one second full travel. Static geometry and door meshes share BVH.
    bool initialize(const assets::StaticScene&,const EntityScene&,collision::Bvh&,std::string&);
    DoorResult request(const InteractionEvent&,const Registry&);
    // Authorized access controller only: idempotently unlock and request open.
    bool unlockAndOpen(EntityId,const Registry&);
    // Environmental event never changes lock state. Explicit requests are idempotent.
    DoorResult signal(EntityId,assets::TriggerAction,const Registry&);
    bool advance(double dt,const collision::Capsule& player,collision::Bvh&,std::string&);
    bool advanceWithPlayer(double dt,collision::CharacterController&,collision::Bvh&,std::string&,std::span<const collision::Capsule> enemies={});
    bool advance(double dt,const collision::Capsule& player,collision::Bvh&,std::string&,std::span<const collision::Capsule> enemies);
    bool reset(collision::Bvh&,std::string&);
    bool restore(const std::vector<DoorState>&,collision::Bvh&,std::string&);
    size_t rebuildCount()const{return rebuildCount_;}
    const std::vector<DoorState>& states()const{return states_;}
    const DoorState* find(EntityId)const;
    std::span<const collision::Source> sources()const{return base_.sources;}
    const std::vector<Position>& offsets()const{return offsets_;}
private:
    size_t rebuildCount_=0;
    collision::CollisionWorld base_;
    std::vector<DoorState> states_;
    std::vector<Position> offsets_;
    bool advanceImpl(double,const collision::Capsule&,collision::CharacterController*,collision::Bvh&,std::string&,std::span<const collision::Capsule> enemies={});
    bool rebuild(const std::vector<DoorState>&,collision::Bvh&,std::vector<Position>&,std::string&)const;
};
}
