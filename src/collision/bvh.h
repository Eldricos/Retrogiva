// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "collision/collision_world.h"
#include <optional>
namespace retrogiva::collision {
struct QueryStats {size_t visitedNodes=0,testedTriangles=0;};
struct RayHit {
    size_t triangle=0,source=0;
    double distance=0;
    Vec3 position{},normal{}; // normal faces against ray, two-sided
    std::array<double,3> barycentric{}; // in original triangle order
};
// Owns immutable triangle snapshot; safe to rebuild/destroy source world.
// Source indices refer to the original CollisionWorld source order.
class Bvh {
public:
    bool build(const CollisionWorld&,std::string& error);
    size_t nodeCount()const{return nodes_.size();}
    size_t triangleCount()const{return triangles_.size();}
    const Triangle* triangle(size_t id)const{return id<triangles_.size()?&triangles_[id]:nullptr;}
    // Broad phase only: closed AABB against triangle AABB, sorted unique IDs.
    // false = invalid query; empty result is valid.
    bool overlap(const Bounds&,std::vector<size_t>&,QueryStats* stats=nullptr)const;
    // Direction normalized internally; finite maxDistance in metres.
    // false = invalid query; true + empty hit = miss. Coplanar rays miss.
    bool raycast(const Vec3& origin,const Vec3& direction,double maxDistance,
                 std::optional<RayHit>&,QueryStats* stats=nullptr,std::optional<size_t> ignoreSource={})const;
    bool segment(const Vec3& start,const Vec3& end,std::optional<RayHit>&,QueryStats* stats=nullptr)const;
private:
    struct Node {Bounds bounds;uint32_t first=0,count=0,left=0,right=0;};
    std::vector<Triangle> triangles_;
    std::vector<uint32_t> order_;
    std::vector<Node> nodes_;
    uint32_t split(uint32_t first,uint32_t count);
    bool cast(const std::array<double,3>&,const std::array<double,3>&,double,
              std::optional<RayHit>&,QueryStats*,std::optional<size_t> ignoreSource={})const;
};
}
