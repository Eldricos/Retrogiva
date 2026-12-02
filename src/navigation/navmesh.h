// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/gltf.h"
#include <optional>
namespace retrogiva::navigation {
using reluva::gfx::Vec3;
constexpr size_t noTriangle=size_t(-1);
constexpr size_t maxTriangles=100000;
constexpr double weldGrid=.001; // metres, deterministic quantized world positions
struct Triangle {
    std::array<Vec3,3> vertices{};
    std::array<size_t,3> neighbours{noTriangle,noTriangle,noTriangle};
    Vec3 center{};
    size_t node=0,component=0;
};
struct Location {size_t triangle=noTriangle,component=0;Vec3 point{};double verticalDistance=0;};
class NavMesh {
public:
    // Transactional. Empty authored navigation is valid.
    bool build(const assets::StaticScene&,std::string&);
    // Vertical projection at the same XZ, nearest surface within maxVertical.
    // False = invalid query; true + empty = no surface.
    bool locate(const Vec3&,double maxVertical,std::optional<Location>&)const;
    const std::vector<Triangle>& triangles()const{return triangles_;}
    size_t components()const{return components_;}
    size_t links()const{return links_;}
    size_t sources()const{return sources_;}
    // Door-tagged bridge triangles remain part of authored topology.
    bool setDoor(size_t node,bool open);
    bool edgeOpen(size_t a,size_t b)const;
    bool nearestReachable(const Vec3& start,const Vec3& goal,double maxDistance,std::optional<Location>&)const;
    size_t doorCount()const{return gates_.size();}
    size_t revision()const{return revision_;}
    const std::vector<size_t>& doorNodes()const{return doorNodes_;}
private:
    struct Gate {size_t node;bool open=false;};
    std::vector<Gate> gates_;
    std::vector<size_t> doorNodes_, triangleGate_;
    size_t revision_=0;
    std::vector<Triangle> triangles_;
    size_t components_=0,links_=0,sources_=0;
};
}
