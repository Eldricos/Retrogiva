// SPDX-License-Identifier: GPL-3.0-or-later
#include "navigation/path.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <tuple>
namespace retrogiva::navigation {
namespace {
double distance(const Vec3& a,const Vec3& b){return std::hypot(double(a[0])-b[0],double(a[1])-b[1],double(a[2])-b[2]);}
}
const char* routeName(RouteStatus s){
    switch(s){case RouteStatus::invalid:return "INVALID";case RouteStatus::offMesh:return "OFF_MESH";
    case RouteStatus::unreachable:return "UNREACHABLE";case RouteStatus::following:return "FOLLOWING";
    case RouteStatus::arrived:return "ARRIVED";case RouteStatus::blocked:return "BLOCKED";default:return "IDLE";}
}
RouteStatus plan(const NavMesh& nav,const Vec3& start,const Vec3& goal,Route& out){
    out={};std::optional<Location> a,b;
    if(!nav.locate(start,.25,a)||!nav.locate(goal,.25,b))return RouteStatus::invalid;
    if(!a||!b)return RouteStatus::offMesh;
    if(a->component!=b->component)return RouteStatus::unreachable;
    const auto& ts=nav.triangles();auto source=a->triangle,dest=b->triangle;
    std::vector<double> cost(ts.size(),std::numeric_limits<double>::infinity());
    std::vector<size_t> parent(ts.size(),noTriangle);
    using Entry=std::tuple<double,double,size_t>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> open;
    cost[source]=0;open.emplace(distance(ts[source].center,ts[dest].center),0,source);
    while(!open.empty()){
        auto [f,g,i]=open.top();open.pop();
        if(g!=cost[i])continue;
        if(i==dest)break;
        for(auto j:ts[i].neighbours){
            if(j==noTriangle||!nav.edgeOpen(i,j))continue;
            double candidate=g+distance(ts[i].center,ts[j].center);
            if(candidate>=cost[j])continue;
            cost[j]=candidate;parent[j]=i;
            open.emplace(candidate+distance(ts[j].center,ts[dest].center),candidate,j);
        }
    }
    if(!std::isfinite(cost[dest]))return RouteStatus::unreachable;
    Route route;
    for(size_t i=dest;;i=parent[i]){route.triangles.push_back(i);if(i==source)break;}
    std::reverse(route.triangles.begin(),route.triangles.end());
    route.points.push_back(a->point);
    for(size_t k=1;k<route.triangles.size();++k){
        auto i=route.triangles[k-1],j=route.triangles[k];
        // Segment from previous portal to this portal lies within convex triangle.
        for(size_t edge=0;edge<3;++edge)if(ts[i].neighbours[edge]==j){
            Vec3 p{};for(int axis=0;axis<3;++axis)p[axis]=(ts[i].vertices[edge][axis]+ts[i].vertices[(edge+1)%3][axis])*.5f;
            route.points.push_back(p);break;
        }
    }
    route.points.push_back(b->point);out=std::move(route);
    return RouteStatus::following;
}
}
