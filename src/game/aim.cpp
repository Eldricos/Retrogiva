// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/aim.h"
#include <cmath>
namespace retrogiva::game {
bool screenAim(const Combat& combat,const Registry& r,const Health& hp,EntityId actor,
               const Position& eye,const Position& camera,const Position& forward,
               const collision::Bvh& tree,ScreenAim& out){
    AimRay cameraRay;
    if(!makeAimRay(camera,forward,cameraRay))return false;
    CombatHit selection;
    if(!combat.trace(r,hp,actor,cameraRay,selection,tree))return false;
    Position dir{};
    for(int j=0;j<3;++j)dir[j]=selection.point[j]-eye[j];
    // A camera-side obstruction behind the player must never reverse the pulse.
    double ahead=0;for(int j=0;j<3;++j)ahead+=double(dir[j])*cameraRay.direction[j];
    if(ahead<.10)dir=cameraRay.direction;
    ScreenAim next;
    if(!makeAimRay(eye,dir,next.ray)||!combat.trace(r,hp,actor,next.ray,next.preview,tree))return false;
    out=next;return true;
}
}
