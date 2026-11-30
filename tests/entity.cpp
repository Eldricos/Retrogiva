// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/entity.h"
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace retrogiva::game;
void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){try{
    Registry r(3);std::string error;EntityId a,b,c,d;
    EntitySpec spec;spec.name="door_a";spec.kind=EntityKind::door;spec.sceneNode=7;
    check(r.create(spec,a,error)&&r.size()==1&&r.find("door_a")==a,"create/name");
    check(r.get(a)->spec.sceneNode==7,"scene binding");
    check(!r.create(spec,d,error)&&!d&&r.size()==1,"duplicate");
    spec.name="";spec.kind=EntityKind::pickup;
    check(r.create(spec,b,error)&&r.create(spec,c,error)&&r.size()==3,"anonymous");
    check(!r.create(spec,d,error)&&!d,"capacity");
    check(r.snapshot()==std::vector<EntityId>{a,b,c},"deterministic order");
    check(r.snapshot(EntityKind::pickup)==std::vector<EntityId>{b,c},"kind query");
    check(r.setEnabled(b,false)&&r.alive(b)&&r.snapshot(true)==std::vector<EntityId>{a,c},"disable");
    check(r.setEnabled(b,true),"enable");
    EntityTransform t;t.position={2,3,4};t.scale={-1,2,1};
    check(r.setTransform(a,t)&&r.get(a)->spec.transform.position==t.position,"transform");
    t.scale[0]=0;check(!r.setTransform(a,t)&&r.get(a)->spec.transform.scale[0]==-1,"invalid scale transactional");
    t={};t.rotation={0,0,0,0};check(!r.setTransform(a,t),"invalid quaternion");
    t={};t.position[0]=std::numeric_limits<float>::infinity();check(!r.setTransform(a,t),"invalid position");
    check(r.destroy(a)&&!r.alive(a)&&!r.find("door_a")&&!r.destroy(a),"destroy");
    spec.name="door_a";spec.kind=EntityKind::door;
    check(r.create(spec,d,error)&&d.slot==a.slot&&d.generation!=a.generation,"reuse");
    check(!r.setEnabled(a,false)&&!r.setTransform(a,{})&&!r.destroy(a)&&r.alive(d),"stale handles");
    auto snapshot=r.snapshot();
    for(auto id:snapshot)check(r.destroy(id),"destroy during snapshot");
    check(r.size()==0&&r.snapshot().empty(),"empty");
    spec.name="bad name";check(!r.create(spec,a,error),"invalid name");
    spec.name="";spec.kind=static_cast<EntityKind>(999);check(!r.create(spec,a,error),"invalid kind");
    spec.kind=EntityKind::generic;check(r.create(spec,a,error),"before clear");
    r.clear();check(!r.alive(a)&&r.size()==0,"clear invalidation");
    check(r.create(spec,b,error)&&b.slot==1&&!r.alive(a),"clear reuse");
    check(r.create(r.get(b)->spec,c,error),"borrowed create");
    r.clear();r.clear();check(r.create(spec,d,error)&&d.slot==1&&!r.alive(b),"repeated clear");
    Registry zero(0);check(!zero.create(spec,a,error),"zero capacity");
    Registry large(maxEntities+1);check(large.capacity()==maxEntities,"capacity limit");
    check(!large.alive({999999,1})&&!large.alive({1,0}),"invalid handles");
    // Reallocation while copying a borrowed anonymous specification.
    check(large.create(spec,a,error)&&large.create(large.get(a)->spec,b,error),"borrow growth");
    for(int i=0;i<10000;++i){
        check(large.destroy(b),"churn destroy");auto old=b;
        check(large.create(spec,b,error)&&!large.alive(old)&&b.slot==old.slot,"churn generation");
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
