// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/combat.h"
namespace retrogiva::game {
struct ScreenAim {
    AimRay ray;
    CombatHit preview;
};
// Camera-centred selection, then player-eye-origin pulse. World collision
// remains authoritative even if the camera can see around an obstacle.
bool screenAim(const Combat&,const Registry&,const Health&,EntityId,
               const Position& eye,const Position& camera,const Position& forward,
               const collision::Bvh&,ScreenAim&);
}
