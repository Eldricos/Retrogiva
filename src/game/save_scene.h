// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/save.h"
#include "game/inventory.h"
#include "game/triggers.h"
namespace retrogiva::game::save {
Snapshot capture(std::string_view scene,const EntityScene&,EntityId,const Health&,const PulseWeapon&,const Inventory&,const Doors&,const Triggers&,const Position& feet,float yaw,float pitch,bool third,bool complete);
// Stage all fallible checks and collision construction before mutating live state.
bool validateScene(const assets::StaticScene&,std::string&);
bool restore(const Snapshot&,EntityScene&,EntityId,Health&,PulseWeapon&,Inventory&,Doors&,Triggers&,collision::Bvh&,collision::CharacterController&,std::string&);
}
