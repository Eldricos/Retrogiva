// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "assets/skinned_glb.h"
namespace retrogiva::assets {
// Blend local TRS before hierarchy evaluation; identical authored matrices
// are preserved. Failure clears output. Inputs must not alias output.
bool blendLocalPoses(std::span<const LocalPose> a,std::span<const LocalPose> b,
                     double weight,std::vector<LocalPose>& out,std::string& error);
struct ClipPlayback {
    size_t clip=0;
    double time=0, speed=1;
    Playback mode=Playback::loop;
};
// One controller per character. Asset must remain alive and unchanged while
// bound; controller does not own it. Failed operations leave state unchanged.
class AnimationPlayer {
public:
    bool reset(const SkinnedAsset&,ClipPlayback,std::string&);
    // Same destination clip/mode/speed is a no-op (time ignored). Zero
    // duration switches immediately. Restart explicitly with reset.
    bool transition(ClipPlayback target,double duration,std::string&);
    bool advance(double seconds,std::string&);
    const std::vector<LocalPose>& pose()const{return current_;}
    bool transitioning()const{return duration_>0;}
    double blendWeight()const{return duration_>0?elapsed_/duration_:1;}
    const ClipPlayback& playback()const{return target_;}
private:
    const SkinnedAsset* asset_=nullptr;
    ClipPlayback target_{},source_{};
    double duration_=0,elapsed_=0;
    bool frozen_=false;
    std::vector<LocalPose> current_,snapshot_;
};
}
