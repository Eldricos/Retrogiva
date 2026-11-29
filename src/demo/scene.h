// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
#include "audio/sound.h"
namespace retrogiva::demo {
struct Mesh {std::vector<reluva::gfx::Vertex> vertices;std::vector<uint32_t> indices;};
Mesh room();
Mesh cube();
Mesh diagnosticMesh();
std::vector<uint8_t> diagnosticTexture(bool checker);
std::vector<uint8_t> texture(bool brass);
struct Camera {
    reluva::gfx::Vec3 eye{0,1.6f,4};
    float yaw=0,pitch=0;
    void turn(float dx,float dy);
    void move(float forward,float sideways,float seconds);
    reluva::gfx::Mat4 viewProjection(float aspect) const;
};
reluva::gfx::Mat4 cubeModel(float seconds);
reluva::audio::Sound tone();
}
