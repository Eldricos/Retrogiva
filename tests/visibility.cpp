// SPDX-License-Identifier: GPL-3.0-or-later
#include "world/visibility.h"
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva::world;
using namespace reluva::gfx;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
IndoorWorld graph(){
    IndoorWorld w;
    for(int i=0;i<4;++i){
        Room r;r.id=RoomId(i+1);r.name=std::to_string(i+1);
        auto &b=r.boundary;b.minimum={-1,-1,-1};b.maximum={1,1,1};
        b.origin={0,0,-double(i)*4};b.inverse={1,0,0,0,1,0,0,0,1};b.rowLength={1,1,1};b.volume=8;
        w.rooms.push_back(r);
    }return w;
}
void link(IndoorWorld &w,RoomId a,RoomId b,float x,float z,float half=.25f){
    Portal p;p.id=PortalId(w.portals.size()+1);p.from=a;p.to=b;p.normal={0,0,-1};p.distance=-z;
    p.polygon={{x-half,-half,z},{x+half,-half,z},{x+half,half,z},{x-half,half,z}};
    w.rooms[a-1].portals.push_back(p.id);w.rooms[b-1].portals.push_back(p.id);w.portals.push_back(p);
}
Mat4 vp(){return perspective(1.57079632679f,1,.1f,100);}
void frustum(){
    auto m=vp();
    check(intersectsFrustum(m,{-1,-1,-3},{1,1,-2}),"inside");
    check(!intersectsFrustum(m,{10,0,-3},{11,1,-2}),"side");
    check(!intersectsFrustum(m,{-1,-1,2},{1,1,3}),"behind");
    check(!intersectsFrustum(m,{-1,-1,-102},{1,1,-101}),"far");
    check(intersectsFrustum(m,{-1,-1,-1},{1,1,1}),"near crossing");
    check(intersectsFrustum(m,{1,0,0},{0,1,1}),"invalid bounds");
}
void portals(){
    auto w=graph();link(w,1,2,0,-2);link(w,2,3,0,-6);link(w,2,4,20,-6);
    auto v=visibleRooms(w,1,{0,0,0},vp());
    check(!v.unrestricted&&v.rooms==std::vector<RoomId>{1,2,3}&&v.includes(0)&&!v.includes(4),"visible chain");
    w.setOpen(2,false);v=visibleRooms(w,1,{},vp());check(v.rooms==std::vector<RoomId>{1,2},"closed");
    w.setOpen(1,false);v=visibleRooms(w,1,{},vp());check(v.rooms==std::vector<RoomId>{1},"closed first");
}
void alternate(){
    auto w=graph();link(w,1,2,-1,-2);link(w,2,3,2,-6); // disjoint windows
    auto v=visibleRooms(w,1,{},vp());check(v.rooms==std::vector<RoomId>{1,2},"narrow aperture");
    link(w,1,2,0.7f,-2);v=visibleRooms(w,1,{},vp());check(v.rooms==std::vector<RoomId>{1,2,3},"alternate path");
    link(w,3,1,0,-8);v=visibleRooms(w,1,{},vp());check(!v.unrestricted&&v.rooms.size()==3,"cycle terminates");
}
void fallback(){
    auto w=graph();link(w,1,2,0,-.01f);
    auto v=visibleRooms(w,1,{},vp());check(!v.unrestricted&&v.includes(2),"near portal conservative");
    v=visibleRooms(w,0,{},vp());check(v.unrestricted&&v.rooms.size()==4,"outside");
    v=visibleRooms(w,1,{0,0,2},vp());check(v.unrestricted,"stale room");
    v=visibleRooms(w,1,{},vp(),1);check(v.unrestricted,"budget");
    w.rooms[1].boundary.origin={0,0,0};v=visibleRooms(w,1,{},vp());check(v.unrestricted,"overlap");
    auto m=vp();m[0]=std::numeric_limits<float>::quiet_NaN();check(visibleRooms(w,1,{},m).unrestricted,"invalid matrix");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];if(t=="frustum")frustum();else if(t=="portals")portals();else if(t=="alternate")alternate();else if(t=="fallback")fallback();else return 2;return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
