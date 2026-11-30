// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/interaction.h"
#include <iostream>
#include <stdexcept>
#include <limits>
using namespace retrogiva::game;
using namespace retrogiva::collision;
void check(bool ok,const char* m){if(!ok)throw std::runtime_error(m);}
EntityId add(Registry& r,EntityKind k,Position p){
    EntitySpec s;s.kind=k;s.transform.position=p;EntityId id;std::string e;
    if(!r.create(s,id,e))throw std::runtime_error(e);return id;
}
Triangle tri(Vec3 a,Vec3 b,Vec3 c){Triangle t;t.vertices={a,b,c};return t;}
int main(){try{
    Registry r;Bvh empty;InteractionTarget target;InteractionConfig cfg;
    Position origin{0,1.2f,0},forward{0,0,-1};
    auto actor=add(r,EntityKind::player,{0,0,0});
    auto a=add(r,EntityKind::door,{0,1.2f,-1.5f});
    auto b=add(r,EntityKind::pickup,{.8f,1.2f,-.8f});
    auto tie=add(r,EntityKind::elevator,{0,1.2f,-1.5f});
    add(r,EntityKind::trigger,{0,1.2f,-.1f});
    add(r,EntityKind::door,{0,1.2f,1});
    add(r,EntityKind::pickup,{0,4,-1});
    check(selectInteraction(r,empty,origin,forward,cfg,target)&&target.entity==a,"aim and tie");
    check(r.setEnabled(a,false)&&selectInteraction(r,empty,origin,forward,cfg,target)&&target.entity==tie,"disabled");
    check(r.setEnabled(a,true)&&r.setEnabled(tie,false),"restore");
    CollisionWorld world;world.sources.resize(1);world.triangles={
        tri({-.25f,0,-1},{.25f,0,-1},{.25f,3,-1}),
        tri({-.25f,0,-1},{.25f,3,-1},{-.25f,3,-1})};
    Bvh wall;std::string e;check(wall.build(world,e),"wall");
    check(selectInteraction(r,wall,origin,forward,cfg,target)&&target.entity==b,"blocked picks alternative");
    std::optional<InteractionEvent> event;
    check(requestInteraction(r,wall,actor,origin,forward,cfg,event)&&event&&event->target==b,"event");
    check(r.destroy(b)&&requestInteraction(r,wall,actor,origin,forward,cfg,event)&&!event,"stale selection not used");
    check(!requestInteraction(r,wall,a,origin,forward,cfg,event)&&!event,"wrong actor");
    check(r.setEnabled(actor,false)&&!requestInteraction(r,empty,actor,origin,forward,cfg,event),"disabled actor");
    check(!selectInteraction(r,empty,origin,{0,1,0},cfg,target)&&!target.entity,"vertical direction invalid");
    cfg.reach=std::numeric_limits<double>::infinity();
    check(!selectInteraction(r,empty,origin,forward,cfg,target),"invalid config");
    cfg={};check(selectInteraction(r,empty,origin,{1,0,0},cfg,target)&&!target.entity,"look away");
    Registry endpoints;auto panel=add(endpoints,EntityKind::keycardReader,{0,1.2f,-1});
    check(selectInteraction(endpoints,wall,origin,forward,cfg,target)&&target.entity==panel,"wall mounted point");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
