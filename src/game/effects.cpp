// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/effects.h"
#include <cmath>
#include <algorithm>
namespace retrogiva::game {
namespace {
using particles::Style;
using particles::Mode;
bool finite(const Position& p){for(float x:p)if(!std::isfinite(x)||std::abs(x)>99900)return false;return true;}
Style glow(bool enemy=false){
    Style s;s.mode=Mode::additive;s.lifetime=.25f;s.sizeStart=.14f;s.sizeEnd=.025f;
    s.colorStart=enemy?std::array<uint8_t,4>{255,145,45,220}:std::array<uint8_t,4>{85,220,255,230};
    s.colorEnd={40,80,120,0};return s;
}
Style sparks(bool target){
    auto s=glow();s.lifetime=.55f;s.sizeStart=.09f;s.spread={1.5f,1.5f,1.5f};s.velocity={0,.65f,0};s.acceleration={0,-3,0};
    s.colorStart=target?std::array<uint8_t,4>{110,235,255,255}:std::array<uint8_t,4>{255,195,85,255};
    return s;
}
}
bool Effects::reset(const assets::StaticScene& scene,std::string& error){
    error.clear();particles::Pool next(1024,42);size_t count=0;
    for(const auto& n:scene.nodes){
        if(!n.active||n.metadata.kind!=assets::ObjectKind::particle_emitter)continue;
        particles::Emitter e;e.position={n.world[12],n.world[13],n.world[14]};
        if(n.metadata.resource=="steam"){
            e.style.velocity={0,.65f,0};e.style.spread={.12f,.15f,.12f};e.style.lifetime=2;
            e.style.sizeStart=.18f;e.style.sizeEnd=.65f;e.style.colorStart={185,205,225,180};e.style.colorEnd={130,150,175,0};e.rate=24;
        }else if(n.metadata.resource=="motes"){
            e.style=glow();e.style.velocity={0,.25f,0};e.style.spread={.35f,.15f,.35f};e.style.lifetime=2;
            e.style.colorStart={255,195,90,180};e.style.sizeStart=.08f;e.rate=12;
        }else{error="Unknown particle emitter preset";return false;}
        size_t id;if(!next.addEmitter(e,id)){error="Invalid particle emitter or capacity exceeded";return false;}++count;
    }
    pool_=std::move(next);emitters_=count;stats_={};lastShot_=0;return true;
}
bool Effects::enableEmitters(bool enabled){for(size_t i=0;i<emitters_;++i)if(!pool_.enable(i,enabled))return false;return true;}
bool Effects::trail(const Position& from,const Position& to,bool enemy){
    auto s=glow(enemy);s.lifetime=.16f;s.sizeStart=.12f;
    const double d=std::hypot(double(to[0])-from[0],double(to[1])-from[1],double(to[2])-from[2]);
    const size_t count=size_t(std::clamp(std::ceil(d/.2),1.,120.));
    for(size_t i=0;i<count;++i){
        // Endpoint reserved for impact. Stay on the resolved segment.
        float t=(float(i)+.5f)/float(count);Position p{};
        for(int j=0;j<3;++j)p[j]=from[j]+(to[j]-from[j])*t;
        if(!pool_.burst(p,s,1))return false;
    }
    return true;
}
bool Effects::shot(const CombatEvent& e,const Position& feet){
    if(!e.shot.sequence||e.shot.sequence<=lastShot_||!finite(e.shot.aim.origin)||!finite(e.hit.point)||!finite(feet))return false;
    auto origin=e.shot.aim.origin;auto point=e.hit.point;
    auto flash=glow();flash.sizeStart=.28f;flash.lifetime=.12f;
    // Offset the origin flash toward the endpoint without going beyond it.
    Position start{};for(int j=0;j<3;++j)start[j]=origin[j]+(point[j]-origin[j])*.02f;
    if(!pool_.burst(start,flash,1)||!trail(origin,point,false))return false;
    if(e.hit.kind!=HitKind::miss){
        Position impact{};for(int j=0;j<3;++j)impact[j]=point[j]+(origin[j]-point[j])*.005f;
        if(!pool_.burst(impact,sparks(e.hit.kind==HitKind::target),16))return false;
    }
    if(e.health.result==HealthResult::killed&&e.hit.kind==HitKind::target){
        auto p=feet;p[1]+=.9f;auto s=sparks(true);s.lifetime=.85f;s.spread={2,2,2};
        if(!pool_.burst(p,s,32))return false;
        ++stats_.deaths;
    }
    lastShot_=e.shot.sequence;++stats_.shots;
    if(e.hit.kind==HitKind::world)++stats_.world;else if(e.hit.kind==HitKind::target)++stats_.targets;else ++stats_.misses;
    return true;
}
bool Effects::enemyPulse(const Position& from,const Position& to){
    if(!finite(from)||!finite(to))return false;
    auto s=glow(true);s.sizeStart=.3f;s.lifetime=.2f;
    if(!pool_.burst(from,s,1)||!trail(from,to,true)||!pool_.burst(to,s,1))return false;
    ++stats_.enemyPulses;return true;
}
bool validateEffects(const assets::StaticScene& scene,std::string& error){
    auto fail=[&](const char* s){error=s;return false;};
    Effects fx;if(!fx.reset(scene,error))return false;
    if(fx.emitters()!=2)return fail("Expected two authored emitters");
    for(int i=0;i<8;++i)if(!fx.advance(.25))return false;
    if(fx.pool().live().size()!=72)return fail("Emitter population");
    if(!fx.enableEmitters(false))return false;
    for(int i=0;i<8;++i)if(!fx.advance(.25))return false;
    if(!fx.pool().live().empty())return fail("Emitter drain");
    CombatEvent e;e.shot.sequence=1;e.shot.aim.origin={0,1,2};e.hit.point={0,1,0};e.hit.kind=HitKind::world;
    if(!fx.shot(e,{})||fx.stats().world!=1||fx.stats().shots!=1)return fail("World effect");
    auto before=fx.pool().stats().spawned;
    if(fx.shot(e,{})||fx.pool().stats().spawned!=before)return fail("Duplicate shot");
    for(const auto& p:fx.pool().live())if(p.position[2]<0||p.position[2]>2)return fail("Effect beyond endpoint");
    e.shot.sequence=2;e.hit.kind=HitKind::target;e.health.result=HealthResult::killed;
    if(!fx.shot(e,{0,0,0})||fx.stats().targets!=1||fx.stats().deaths!=1)return fail("Target effect");
    e.shot.sequence=3;e.hit.kind=HitKind::miss;e.health={};
    if(!fx.shot(e,{})||fx.stats().misses!=1||fx.stats().deaths!=1)return fail("Miss effect");
    if(!fx.enemyPulse({0,1,0},{0,1,1})||fx.stats().enemyPulses!=1)return fail("Enemy pulse");
    for(int i=0;i<100;++i)if(!fx.enemyPulse({0,1,0},{0,1,2}))return false;
    if(fx.pool().live().size()!=1024||!fx.pool().stats().dropped)return fail("Effect capacity");
    if(!fx.reset(scene,error)||!fx.pool().live().empty()||fx.stats().shots||fx.stats().enemyPulses||fx.pool().stats().dropped)return fail("Effect reset");
    e.shot.sequence=1;if(!fx.shot(e,{}))return fail("Sequence reset");
    return true;
}
}
