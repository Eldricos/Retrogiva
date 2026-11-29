// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/retro.h"
#include "common/config.h"
#include "common/system.h"
namespace retrogiva::retro {
struct RenderConfig {
    Profile profile=Profile::late90s;
    int width=640,height=480;
    ColorMode frame=ColorMode::dither565,texture=ColorMode::rgba8888;
    Sampling sampling=Sampling::bilinearMip;
    reluva::DisplayOptions display;
    int fog=1;
    bool lights=true,steam=true,materials=true,cull=true;
};
RenderConfig preset(Profile p);
bool valid(const RenderConfig &c);
RenderConfig readConfig(const reluva::Config &ini);
void writeConfig(reluva::Config &ini,const RenderConfig &c);
bool writePpm(const std::filesystem::path &path,int width,int height,const std::vector<uint8_t>& rgba);
struct Comparison {size_t pixels=0,mismatched=0;unsigned maxError=0;bool valid=false;};
Comparison compareFrame(const std::vector<uint8_t>& reference,const std::vector<uint8_t>& actual,int width,int height,ColorMode mode);
}
