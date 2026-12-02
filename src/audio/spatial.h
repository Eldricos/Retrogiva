// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "audio/mixer.h"
#include "graphics/gfx3d.h"
#include <map>
#include <span>
namespace retrogiva::spatial {
using reluva::gfx::Vec3;
using reluva::audio::Mixer;
using reluva::audio::Sound;
using reluva::audio::SoundHandle;
constexpr size_t maxVoices=32,maxSounds=64;
struct Listener {Vec3 position{},forward{0,0,-1};};
struct Source {Vec3 position{};float gain=1,nearDistance=1,farDistance=12;};
struct Mix {float distance=0,gain=0,pan=0;};
bool evaluate(const Listener&,const Source&,Mix&);
struct Voice {SoundHandle handle=0;Source source;Mix mix;bool loop=false;};
struct Stats {uint64_t started=0,finished=0,dropped=0;};
class Space {
public:
    explicit Space(Mixer& mixer):mixer_(mixer){voices_.reserve(maxVoices);}
    ~Space(){reset();}
    Space(const Space&)=delete;
    Space& operator=(const Space&)=delete;
    bool add(std::string name,std::shared_ptr<const Sound>);
    bool listener(const Listener&);
    SoundHandle play(const std::string&,const Source&,bool loop=false);
    bool move(SoundHandle,const Source&);
    bool stop(SoundHandle);
    void update();
    void mute(bool value);
    void reset();
    bool muted()const{return muted_;}
    std::span<const Voice> voices()const{return voices_;}
    const Stats& stats()const{return stats_;}
    size_t sounds()const{return sounds_.size();}
private:
    Mixer& mixer_;
    Listener listener_;
    std::map<std::string,std::shared_ptr<const Sound>> sounds_;
    std::vector<Voice> voices_;
    Stats stats_;
    bool muted_=false;
    void apply(Voice&);
};
std::shared_ptr<const Sound> diagnosticTone(int hz,bool loop);
bool validate(std::string&);
}
