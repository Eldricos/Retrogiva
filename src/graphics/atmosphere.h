// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
namespace retrogiva::atmosphere {
using namespace reluva::gfx;
struct Fog {Vec3 color{};float nearDistance=0,farDistance=0,density=0;};
bool valid(const Fog &f);
bool enabled(const Fog &f);
float amount(const Fog &f,float distance);
struct Light {Vec3 position{},color{1,1,1};float radius=1,intensity=1;};
bool valid(const Light &l);
std::vector<VertexLight> selectLights(const std::vector<Light>& lights,const Vec3 &center);
struct Flicker {float low=0.6f,high=1,frequency=3;uint32_t seed=1;};
bool valid(const Flicker &f);
float intensity(const Flicker &f,float seconds);
struct Steam {Vec3 origin{};float radius=1,opacity=.25f;Vec3 color{.55f,.6f,.65f};};
bool valid(const Steam &s);
DynamicLight volume(const Steam &s);
}
