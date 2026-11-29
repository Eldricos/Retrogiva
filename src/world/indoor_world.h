// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/gltf.h"
#include <map>
namespace retrogiva::world {
using RoomId = uint32_t;
constexpr RoomId noRoom=0;
// Dense one-based IDs, stable within one imported scene, not serialized IDs.
struct Room {
    RoomId id=noRoom;
    size_t node=0;
    std::string name; // authored rg_id
    reluva::gfx::Vec3 minimum{},maximum{}; // conservative world AABB of helper
    std::vector<size_t> objects,renderNodes;
};
struct IndoorWorld {
    std::vector<Room> rooms;
    std::vector<RoomId> nodeRooms; // scene node -> primary room, zero unassigned/inactive
    std::map<std::string,RoomId,std::less<>> roomIds;
    std::vector<size_t> unassignedObjects,unassignedRenderNodes,portalNodes;
    const Room *find(RoomId id)const;
    RoomId find(std::string_view name)const;
};
// Build from a resolved static scene. Output cleared on failure.
// Explicit rg_room only; no spatial inference or parent inheritance.
bool build(const assets::StaticScene &scene,IndoorWorld &out,std::string &error);
}
