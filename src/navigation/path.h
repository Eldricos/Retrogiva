// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "navigation/navmesh.h"
namespace retrogiva::navigation {
enum class RouteStatus { idle, invalid, offMesh, unreachable, following, arrived, blocked };
const char* routeName(RouteStatus);
struct Route {std::vector<size_t> triangles;std::vector<Vec3> points;};
// A* over triangle centroids, with shared-edge midpoints and in-triangle
// segments. No funnel smoothing; authored mesh must provide clearance.
RouteStatus plan(const NavMesh&,const Vec3& start,const Vec3& goal,Route&);
}
