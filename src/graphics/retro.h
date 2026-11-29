// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
#include <string_view>
namespace retrogiva::retro {
using ColorMode = reluva::gfx::FrameColorMode;
enum class Sampling { nearest, bilinear, bilinearMip, trilinear, nearestMip };
constexpr int samplingCount=5;
reluva::gfx::TextureParams sampler(Sampling mode);
std::string_view name(Sampling mode);
enum class TextureLimit { unrestricted, retro256, retro128, retro64 };
bool validTextureSize(int width,int height,TextureLimit limit);
struct Extent { int width,height; };
struct PresentationRect { int x,y,width,height; };
PresentationRect presentationRect(Extent source,Extent output,bool integerScaling);
enum class Profile { reference, late90s, sharp };
struct Settings {
    int width=640,height=480;
    ColorMode color=ColorMode::dither565;
    reluva::gfx::TextureParams sampler;
};
Settings settings(Profile profile);
std::string_view name(Profile profile);
uint16_t pack565(uint8_t r,uint8_t g,uint8_t b,int x,int y,bool dither);
std::array<uint8_t,3> unpack565(uint16_t value);
// Quantize RGB in place, preserving alpha; rejects invalid dimensions/size.
bool quantize(std::vector<uint8_t>& rgba,int width,int height,ColorMode mode);
}
