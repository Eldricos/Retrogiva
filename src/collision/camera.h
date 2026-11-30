// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision/sweep.h"
namespace retrogiva::collision {
struct CameraConfig { double radius=.2, clearance=.02, recoverySpeed=12.; };
struct CameraState { double distance=0; bool initialized=false; };
struct CameraResult { Vec3 position{}; double distance=0; bool obstructed=false, anchorBlocked=false, reducedRadius=false; double radiusUsed=0, limit=0; };
// Stateless geometry query plus caller-owned recovery state. Invalid input leaves
// state and output unchanged. An overlapping anchor retries with a near-plane-safe smaller sphere;
// if still overlapping, reports anchorBlocked and collapses to the anchor.
bool resolveCamera(const Bvh&,const Vec3& anchor,const Vec3& desired,double dt,
                   const CameraConfig&,CameraState&,CameraResult&);
struct FollowCameraState {
    CameraState boom;
    double pitch=0;
    bool initialized=false,fallback=false,adjusted=false;
};
struct FollowCameraResult {
    CameraResult camera;
    Vec3 target{};
    double pitch=0; // effective look pitch; requested mouse pitch remains unchanged
    bool adjusted=false,fallback=false;
};
// Character mode only. Target at torso height; conservative horizontal
// self-clearance envelope for the diagnostic avatar, not animated mesh CCD.
// On failure state/output unchanged. Fallback is eye-height first person.
bool resolveFollowCamera(const Bvh&,const Vec3& feet,double yaw,double requestedPitch,
                         double dt,FollowCameraState&,FollowCameraResult&);
}
