// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/gltf.h"
namespace retrogiva::collision {
using reluva::gfx::Vec3;
struct Bounds {Vec3 minimum{},maximum{};};
// IDs are indices into the owning CollisionWorld, not serialized IDs.
// Triangles are two-sided; winding is corrected for mirrored transforms.
struct Triangle {
    std::array<Vec3,3> vertices{};
    Vec3 normal{};
    Bounds bounds;
    size_t source=0,primitive=0,triangle=0;
};
struct Source {
    size_t node=0;
    std::string id,room;
    size_t firstTriangle=0,triangleCount=0;
    Bounds bounds;
};
struct CollisionWorld {
    std::vector<Source> sources;
    std::vector<Triangle> triangles;
    Bounds bounds;
    bool hasBounds=false;
};
// Explicit active collision helpers only. Empty world is valid. Output is
// transactional; malformed, nonfinite, singular or degenerate geometry fails.
// Collision is independent of render visibility and portal connectivity.
bool build(const assets::StaticScene&,CollisionWorld&,std::string& error,bool includeDoors=false);
}
