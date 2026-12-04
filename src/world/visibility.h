// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world/indoor_world.h"
namespace retrogiva::world {
struct Visibility {
    bool unrestricted=true;
    std::vector<RoomId> rooms; // sorted, includes current room
    size_t traversals=0;
    bool includes(RoomId id)const;
};
// Conservative portal screen rectangles propagated to a fixed point.
// Outside, invalid input, ambiguous camera room, or budget exhaustion => all rooms.
Visibility visibleRooms(const IndoorWorld &world,RoomId current,const reluva::gfx::Vec3 &eye,
                        const reluva::gfx::Mat4 &viewProjection,size_t budget=16384);
// Prepare once per frame; retains the reference clip-space tolerance and
// corner arithmetic. Invalid bounds/matrix => visible.
class PreparedFrustum {
public:
    explicit PreparedFrustum(const reluva::gfx::Mat4&);
    bool intersects(const reluva::gfx::Vec3& minimum,const reluva::gfx::Vec3& maximum)const;
private:
    std::array<double,16> matrix_{};
    bool valid_=false;
};
// Reference homogeneous frustum test; invalid bounds/matrix => visible.
bool intersectsFrustum(const reluva::gfx::Mat4 &viewProjection,const reluva::gfx::Vec3 &minimum,
                       const reluva::gfx::Vec3 &maximum);
}
