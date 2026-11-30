// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/gltf.h"
#include <map>
namespace retrogiva::world {
using RoomId = uint32_t;
constexpr RoomId noRoom=0;
// Dense one-based IDs, stable within one imported scene, not serialized IDs.
// Author a box helper in mesh-local coordinates. World affine transforms
// (including rotation, nonuniform scale, reflection and shear) are supported.
struct RoomVolume {
    std::array<double,3> minimum{},maximum{},origin{};
    std::array<double,9> inverse{}; // row-major inverse linear transform
    std::array<double,3> rowLength{};
    double volume=0;
    bool contains(const reluva::gfx::Vec3 &point,double tolerance=0)const;
};
using PortalId=uint32_t;
constexpr PortalId noPortal=0;
struct Portal {
    PortalId id=noPortal;
    size_t node=0;
    std::string name;
    RoomId from=noRoom,to=noRoom;
    std::vector<reluva::gfx::Vec3> polygon; // ordered convex boundary, world space
    std::array<double,3> normal{}; // unit, oriented from source room toward destination
    double distance=0; // dot(normal, point) = distance
    bool open=true;
    RoomId other(RoomId room)const{return room==from?to:room==to?from:noRoom;}
};
struct Room {
    RoomId id=noRoom;
    size_t node=0;
    std::string name; // authored rg_id
    reluva::gfx::Vec3 minimum{},maximum{}; // conservative world AABB of helper
    RoomVolume boundary;
    std::vector<size_t> objects,renderNodes;
    std::vector<PortalId> portals;
};
struct IndoorWorld {
    std::vector<Room> rooms;
    std::vector<Portal> portals;
    std::map<std::string,PortalId,std::less<>> portalIds;
    std::vector<RoomId> nodeRooms; // scene node -> primary room, zero unassigned/inactive
    std::map<std::string,RoomId,std::less<>> roomIds;
    std::vector<size_t> unassignedObjects,unassignedRenderNodes,portalNodes;
    const Room *find(RoomId id)const;
    RoomId find(std::string_view name)const;
    const Portal *portal(PortalId id)const;
    PortalId portal(std::string_view name)const;
    bool setOpen(PortalId id,bool open);
    std::vector<RoomId> connected(RoomId start)const;
    // Prefer previous room within exit tolerance; otherwise exact containment,
    // smallest world volume then lowest ID. Outside/nonfinite => noRoom.
    RoomId locate(const reluva::gfx::Vec3 &point,RoomId previous=noRoom,double exitTolerance=.02)const;
};
// Build from a resolved static scene. Output cleared on failure.
// Explicit rg_room only; no spatial inference or parent inheritance.
bool build(const assets::StaticScene &scene,IndoorWorld &out,std::string &error);
}
