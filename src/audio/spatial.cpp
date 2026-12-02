// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/spatial.h"
#include <algorithm>
#include <cmath>
namespace retrogiva::spatial {
namespace {
bool finite(const Vec3& p){for(float x:p)if(!std::isfinite(x)||std::abs(x)>1000000)return false;return true;}
bool valid(const Listener& l){return finite(l.position)&&finite(l.forward)&&std::hypot(l.forward[0],l.forward[2])>1e-6;}
int volume(float gain){return int(std::lround(gain*reluva::audio::kMaxVolume));}
int pan(float p){return int(std::lround(p*reluva::audio::kMaxPan));}
}
bool evaluate(const Listener& l,const Source& s,Mix& out){
    if(!valid(l)||!finite(s.position)||!std::isfinite(s.gain)||s.gain<0||s.gain>1||
        !std::isfinite(s.nearDistance)||!std::isfinite(s.farDistance)||s.nearDistance<0||s.farDistance<=s.nearDistance||s.farDistance>1000000)return false;
    double x=double(s.position[0])-l.position[0],y=double(s.position[1])-l.position[1],z=double(s.position[2])-l.position[2];
    double distance=std::hypot(x,y,z),horizontal=std::hypot(x,z),heading=std::hypot(l.forward[0],l.forward[2]);
    double p=horizontal>1e-6?(-l.forward[2]*x+l.forward[0]*z)/(heading*horizontal):0;
    double t=std::clamp((distance-s.nearDistance)/(s.farDistance-s.nearDistance),0.,1.);
    out={float(distance),float(s.gain*(1-t)*(1-t)),float(std::clamp(p,-1.,1.))};return true;
}
bool Space::add(std::string name,std::shared_ptr<const Sound> s){
    if(name.empty()||name.size()>128||sounds_.size()>=maxSounds||!s||s->channels!=1||s->rate<8000||s->rate>192000||
       !s->frames()||s->frames()>size_t(s->rate)*60||s->loopStart>=s->frames()||
       (s->loopEnd&&(s->loopEnd>s->frames()||s->loopEnd<=s->loopStart)))return false;
    return sounds_.emplace(std::move(name),std::move(s)).second;
}
bool Space::listener(const Listener& l){if(!valid(l))return false;listener_=l;return true;}
void Space::apply(Voice& v){
    evaluate(listener_,v.source,v.mix);
    mixer_.setVolume(v.handle,muted_?0:volume(v.mix.gain));
    mixer_.setPan(v.handle,pan(v.mix.pan));
}
void Space::update(){
    auto before=voices_.size();
    std::erase_if(voices_,[&](const Voice& v){return !mixer_.isPlaying(v.handle);});
    stats_.finished+=before-voices_.size();
    for(auto& v:voices_)apply(v);
}
SoundHandle Space::play(const std::string& name,const Source& s,bool loop){
    auto it=sounds_.find(name);Mix mix;
    if(it==sounds_.end()||!evaluate(listener_,s,mix))return 0;
    update();
    if(voices_.size()>=maxVoices){++stats_.dropped;return 0;}
    auto handle=mixer_.play(it->second,reluva::audio::SoundType::kEffects,muted_?0:volume(mix.gain),pan(mix.pan),loop);
    if(!handle)return 0;
    voices_.push_back({handle,s,mix,loop});++stats_.started;return handle;
}
bool Space::move(SoundHandle h,const Source& s){
    Mix mix;if(!evaluate(listener_,s,mix))return false;
    for(auto& v:voices_)if(v.handle==h&&mixer_.isPlaying(h)){v.source=s;apply(v);return true;}return false;
}
bool Space::stop(SoundHandle h){
    auto it=std::find_if(voices_.begin(),voices_.end(),[&](const Voice& v){return v.handle==h;});
    if(it==voices_.end())return false;
    mixer_.stop(h);voices_.erase(it);++stats_.finished;return true;
}
void Space::mute(bool value){muted_=value;for(auto& v:voices_)apply(v);}
void Space::reset(){for(auto& v:voices_)mixer_.stop(v.handle);voices_.clear();stats_={};muted_=false;listener_={};}
std::shared_ptr<const Sound> diagnosticTone(int hz,bool loop){
    if(hz<80||hz>2000)return {};
    auto s=std::make_shared<Sound>();s->rate=24000;s->channels=1;s->format=1;
    size_t n=loop?24000:6000;s->samples.resize(n);
    constexpr double tau=6.283185307179586;
    for(size_t i=0;i<n;++i){
        double t=double(i)/s->rate;
        double envelope=loop?(.65+.35*std::sin(tau*2*t)):std::min({1.,double(i)/240.,double(n-1-i)/1200.});
        s->samples[i]=int16_t(std::lround(1800*envelope*std::sin(tau*hz*t)));
    }
    return s;
}
bool validate(std::string& error){
    auto fail=[&](const char* m){error=m;return false;};
    Listener l;Source s{{1,0,0},1,1,9};Mix m;
    if(!evaluate(l,s,m)||m.pan!=1||m.gain!=1)return fail("Right");
    s.position={-1,0,0};if(!evaluate(l,s,m)||m.pan!=-1)return fail("Left");
    l.forward={0,0,1};if(!evaluate(l,s,m)||m.pan!=1)return fail("Rotation");
    l={};s.position={0,0,-5};if(!evaluate(l,s,m)||m.pan!=0||std::abs(m.gain-.25f)>1e-6)return fail("Attenuation");
    s.position={0,0,-9};if(!evaluate(l,s,m)||m.gain!=0)return fail("Range");
    s.position={0,0,0};if(!evaluate(l,s,m)||m.pan!=0||m.gain!=1)return fail("Coincident");
    s.farDistance=0;if(evaluate(l,s,m))return fail("Invalid source");
    Mixer mixer(24000);Space space(mixer);auto tone=diagnosticTone(440,false);
    if(!space.add("tone",tone)||space.add("tone",tone)||!space.add("loop",diagnosticTone(220,true)))return fail("Shared resources");
    s={{1,0,0},1,1,9};auto h=space.play("tone",s);if(!h)return fail("Play");
    std::vector<int16_t> pcm(480*2);mixer.mix(pcm.data(),480);
    bool audible=false;for(size_t i=0;i<pcm.size();i+=2){if(pcm[i])return fail("PCM right pan");audible|=pcm[i+1]!=0;}if(!audible)return fail("Silent PCM");
    if(!space.move(h,{{-1,0,0},1,1,9}))return fail("Move");
    mixer.mix(pcm.data(),480);audible=false;
    for(size_t i=0;i<pcm.size();i+=2){if(pcm[i+1])return fail("PCM left pan");audible|=pcm[i]!=0;}if(!audible)return fail("Silent left");
    space.mute(true);mixer.mix(pcm.data(),480);for(auto v:pcm)if(v)return fail("Mute");
    space.mute(false);std::vector<int16_t> drain(14000);mixer.mix(drain.data(),7000);space.update();
    if(!space.voices().empty()||space.stats().finished!=1)return fail("One-shot cleanup");
    for(size_t i=0;i<maxVoices;++i)if(!space.play("loop",s,true))return fail("Loop start");
    if(space.play("loop",s,true)||space.stats().dropped!=1||space.voices().size()!=maxVoices)return fail("Voice capacity");
    std::vector<int16_t> longer(50000);mixer.mix(longer.data(),25000);space.update();
    if(space.voices().size()!=maxVoices)return fail("Loop lifecycle");
    auto first=space.voices().front().handle;if(!space.stop(first)||mixer.isPlaying(first))return fail("Stop");
    space.reset();if(!space.voices().empty()||space.stats().started||mixer.isTypePlaying(reluva::audio::SoundType::kEffects)||space.sounds()!=2)return fail("Reset");
    return true;
}
}
