// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/gameplay_audio.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::game {
namespace {
struct Preset {const char* name;double seconds,hz,endHz,noise;float gain,range;bool loop;};
constexpr std::array<Preset,cueCount> presets{{
    {"pulse",.22,760,160,.23,.55f,16,false},
    {"world",.18,1450,760,.55,.48f,12,false},
    {"target",.24,1120,250,.45,.48f,12,false},
    {"enemy",.28,330,90,.32,.55f,14,false},
    {"death",.65,190,45,.62,.55f,14,false},
    {"reload",.35,520,240,.55,.42f,7,false},
    {"ready",.12,950,1200,.08,.35f,7,false},
    {"step",.15,180,90,.42,.36f,8,false},
    {"door",.65,110,65,.45,.45f,12,true},
    {"lift",.8,72,54,.25,.45f,12,true},
    {"collect",.22,600,1200,.05,.4f,8,false},
    {"grant",.26,440,880,.06,.4f,8,false},
    {"deny",.24,150,110,.12,.4f,8,false},
    {"steam",1,170,170,.96,.28f,9,true},
    {"machine",1,96,96,.12,.32f,11,true}
}};
std::shared_ptr<const spatial::Sound> make(Cue c){
    const auto& p=presets[size_t(c)];auto sound=std::make_shared<spatial::Sound>();
    sound->rate=24000;sound->channels=1;sound->format=1;
    size_t n=size_t(std::lround(p.seconds*sound->rate));sound->samples.resize(n);
    uint32_t rng=0x12345678u+uint32_t(c)*7919u;double phase=0,low=0;
    constexpr double tau=6.283185307179586;
    for(size_t i=0;i<n;++i){
        double t=double(i)/double(n-1);
        rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
        double noise=2.*double(rng>>8)/16777216.-1.;
        low=.83*low+.17*noise;
        phase+=tau*(p.hz+(p.endHz-p.hz)*t)/sound->rate;
        double wave=.72*std::sin(phase)+.2*std::sin(phase*2.73)+.08*std::sin(phase*4.1);
        double env=std::min({1.,double(i)/144.,double(n-1-i)/240.});
        if(!p.loop)env*=std::exp(-3*t);
        else env*=.75+.25*std::sin(tau*t*3);
        if(c==Cue::reload)env*=.25+.75*std::pow(std::abs(std::sin(tau*2.5*t)),5);
        sound->samples[i]=int16_t(std::lround(3200*env*((1-p.noise)*wave+p.noise*(c==Cue::steam?noise:low))));
    }
    return sound;
}
spatial::Source source(Cue c,const Position& p){const auto& s=presets[size_t(c)];return {p,s.gain,1,s.range};}
}
const char* cueName(Cue c){return size_t(c)<cueCount?presets[size_t(c)].name:"unknown";}
bool importAudio(const assets::StaticScene& scene,std::vector<AmbientSound>& out,std::string& error){
    std::vector<AmbientSound> next;
    for(const auto& n:scene.nodes){
        if(!n.active||n.metadata.kind!=assets::ObjectKind::audio_emitter)continue;
        Cue c;if(n.metadata.resource=="steam")c=Cue::steam;else if(n.metadata.resource=="machine")c=Cue::machine;else continue;
        if(n.mesh>=0||n.metadata.visible||next.size()>=8){error="Invalid gameplay audio emitter "+n.metadata.id;return false;}
        auto s=source(c,{n.world[12],n.world[13],n.world[14]});spatial::Mix m;
        if(!spatial::evaluate({},s,m)){error="Invalid audio source";return false;}
        next.push_back({c,s});
    }
    out=std::move(next);return true;
}
bool GameplayAudio::setup(){for(size_t i=0;i<cueCount;++i){auto c=Cue(i);if(!space_.add(cueName(c),make(c)))return false;}return true;}
void GameplayAudio::reset(const spatial::Listener& l,const std::vector<AmbientSound>& ambient){
    space_.reset();space_.listener(l);stats_={};lastShot_=0;mechanisms_.clear();steps_.clear();loops_.clear();ambient_=ambient;ambientEnabled_=false;this->ambient(true);
}
void GameplayAudio::ambient(bool enabled){
    if(enabled==ambientEnabled_)return;
    ambientEnabled_=enabled;
    if(!enabled){for(auto h:loops_)space_.stop(h);loops_.clear();return;}
    for(const auto& a:ambient_){
        ++stats_.events[size_t(a.cue)];
        auto h=space_.play(cueName(a.cue),a.source,true);
        if(h)loops_.push_back(h);else ++stats_.rejected;
    }
}
void GameplayAudio::cue(Cue c,const Position& p){
    if(size_t(c)>=cueCount)return;
    ++stats_.events[size_t(c)];
    if(!space_.play(cueName(c),source(c,p)))++stats_.rejected;
}
void GameplayAudio::shot(const CombatEvent& e,const Position& feet){
    if(!e.shot.sequence||e.shot.sequence<=lastShot_)return;
    lastShot_=e.shot.sequence;cue(Cue::pulse,e.shot.aim.origin);
    if(e.hit.kind==HitKind::world)cue(Cue::world,e.hit.point);
    if(e.hit.kind==HitKind::target){cue(Cue::target,e.hit.point);if(e.health.result==HealthResult::killed){auto p=feet;p[1]+=.9f;cue(Cue::death,p);}}
}
void GameplayAudio::weapon(WeaponResult r,const Position& p){
    if(r==WeaponResult::reloadStarted)cue(Cue::reload,p);
    else if(r==WeaponResult::reloadComplete)cue(Cue::ready,p);
}
void GameplayAudio::access(AccessResult r,const Position& p){
    if(r==AccessResult::collected)cue(Cue::collect,p);
    else if(r==AccessResult::granted)cue(Cue::grant,p);
    else if(r==AccessResult::denied)cue(Cue::deny,p);
}
void GameplayAudio::seedMechanism(size_t node,double fraction){
    auto& m=mechanisms_[node];if(m.handle)space_.stop(m.handle);m={fraction,0};
}
void GameplayAudio::mechanism(size_t node,bool elevator,double fraction,const Position& p){
    auto& m=mechanisms_[node];bool moving=std::abs(fraction-m.fraction)>1e-9;m.fraction=fraction;
    auto c=elevator?Cue::lift:Cue::door;
    if(!moving){if(m.handle){space_.stop(m.handle);m.handle=0;}return;}
    if(m.handle){space_.move(m.handle,source(c,p));return;}
    ++stats_.events[size_t(c)];m.handle=space_.play(cueName(c),source(c,p),true);
    if(!m.handle)++stats_.rejected;
}
void GameplayAudio::footsteps(EntityId id,const Position& p,bool walking,double dt){
    auto& step=steps_[id.slot];if(step.id!=id)step={id,0};
    if(!walking){step.elapsed=0;return;}
    step.elapsed+=dt;if(step.elapsed>=.38){step.elapsed-=.38;cue(Cue::step,p);}
}
bool validateGameplayAudio(const assets::StaticScene& scene,std::string& error){
    auto fail=[&](const char* s){error=s;return false;};
    std::vector<AmbientSound> ambient;if(!importAudio(scene,ambient,error))return false;
    if(ambient.size()!=2||ambient[0].cue==ambient[1].cue)return fail("Ambient presets");
    spatial::Mixer mixer(24000);spatial::Space space(mixer);GameplayAudio audio(space);
    if(!audio.setup()||space.sounds()!=cueCount)return fail("Sound library");
    audio.reset({},ambient);if(space.voices().size()!=2)return fail("Ambient start");
    CombatEvent e;e.shot.sequence=1;e.shot.aim.origin={0,1,0};e.hit.point={0,1,-2};e.hit.kind=HitKind::world;
    audio.shot(e,{});audio.shot(e,{});
    e.shot.sequence=2;e.hit.kind=HitKind::target;e.health.result=HealthResult::killed;audio.shot(e,{0,0,-2});
    e.shot.sequence=3;e.hit.kind=HitKind::miss;e.health={};audio.shot(e,{});
    audio.cue(Cue::enemy,{0,1,-1});audio.weapon(WeaponResult::reloadStarted,{});audio.weapon(WeaponResult::reloadComplete,{});audio.weapon(WeaponResult::cooldown,{});
    audio.access(AccessResult::collected,{});audio.access(AccessResult::granted,{});audio.access(AccessResult::denied,{});
    audio.mechanism(1,false,.1,{0,0,-2});audio.mechanism(1,false,.2,{0,0,-2});
    audio.mechanism(2,true,.1,{0,0,-2});
    for(int i=0;i<4;++i)audio.footsteps({1,1},{0,0,-2},true,.1);
    const auto& n=audio.stats().events;
    if(n[size_t(Cue::pulse)]!=3)return fail("Shot deduplication");
    for(size_t i=1;i<cueCount;++i)if(n[i]!=1)return fail("Cue event mapping");
    if(audio.stats().rejected)return fail("Unexpected rejection");
    std::vector<int16_t> pcm(48000);mixer.mix(pcm.data(),24000);space.update();
    if(std::none_of(pcm.begin(),pcm.end(),[](auto v){return v!=0;})||space.voices().size()!=4)return fail("PCM or loop lifecycle");
    audio.mechanism(1,false,.2,{});audio.mechanism(2,true,.1,{});audio.ambient(false);
    if(!space.voices().empty())return fail("Loop stop");
    audio.reset({},ambient);if(space.voices().size()!=2||audio.stats().events[size_t(Cue::pulse)])return fail("Reset");
    audio.seedMechanism(42,.75);audio.mechanism(42,false,.75,{});
    if(space.voices().size()!=2||audio.stats().events[size_t(Cue::door)])return fail("Restored stationary mechanism cue");
    audio.mechanism(42,false,.8,{});
    if(space.voices().size()!=3||audio.stats().events[size_t(Cue::door)]!=1)return fail("Restored moving mechanism cue");
    audio.mechanism(42,false,.8,{});
    if(space.voices().size()!=2)return fail("Restored mechanism stop");
    for(int i=0;i<64;++i)audio.cue(Cue::pulse,{});
    if(space.voices().size()!=32||space.stats().dropped!=34||audio.stats().rejected!=34)return fail("Capacity");
    return true;
}
}
