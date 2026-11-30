// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world/indoor_world.h"
namespace retrogiva::world {
struct SceneLight {size_t node=0;std::string name;RoomId room=noRoom;atmosphere::Light value;assets::LightProperties properties;uint32_t seed=0;};
std::vector<SceneLight> sceneLights(const assets::StaticScene&,const IndoorWorld&);
float lightFactor(const SceneLight&,float seconds);
std::vector<atmosphere::Light> lightsFor(std::span<const SceneLight>,RoomId,const reluva::gfx::Vec3 &lo,const reluva::gfx::Vec3 &hi,float seconds);
}
