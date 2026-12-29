// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
namespace reluva::gfx {
// The layouts of draw.vert's and draw.frag's uniform blocks (std140).
struct DeformUniforms {
    float a[4];
    float b[4];
    float c[4];
};
struct VertexUniforms {
    float viewProj[16];
    float model[16];
    float eye[4];
    float preRow0[4];
    float preRow1[4];
    float postRow0[4];
    float postRow1[4];
    float turb[4];
    float texVec0[4];
    float texVec1[4];
    float color[4];
    float mode[4];
    float mode2[4];
    float fogPlane[4];
    float ambient[4];
    float directed[4];
    float lightDir[4];
    DeformUniforms deforms[2];
    float fillColor[2][4];
    float fillDir[2][4];
    float matAmbient[4]; // w: 1 to light as Direct3D does
    float matEmissive[4];
    float linearFog[4]; // x, y: where the fog starts and is complete (y 0: none); z: 1 for screenDepth;
                        // w: 1 for specularFromNormal
    float vlPos[gfx::kMaxVertexLights][4];   // xyz, radius
    float vlColor[gfx::kMaxVertexLights][4]; // rgb
    float vlParams[4];                       // count, scale, specular
};
struct FragmentUniforms {
    float params[4];
    float fog[4];   // rgb, and DrawCall::tableFog (-1: vertex fog)
    float blend[4]; // blendOut's factors (draw); z, w: AlphaTest::kCompare's function and reference (0-255)
    float lightCount[4];
    float lightPos[gfx::kMaxDynamicLights][4]; // xyz, radius
    float lightColor[gfx::kMaxDynamicLights][4];
    float linearFogColor[4];
    float atmosphere[4]; // density, near distance, overlay flag, unused
};

static_assert(sizeof(DeformUniforms)==12*sizeof(float));
static_assert(sizeof(VertexUniforms)==(32+4*(15+6+4+3+2*kMaxVertexLights+1))*sizeof(float));
static_assert(sizeof(FragmentUniforms)==(6+2*kMaxDynamicLights)*4*sizeof(float));

// Renderer-thread scratch. Only camera fields, constant-zero lanes and
// shared fragment light arrays survive between draws. No DrawCall caching.
// Call invalidateView/Lights whenever the corresponding source changes.
class UniformPacker {
public:
    void setReuse(bool reuse) noexcept {
        reuse_=reuse;vertex_={};fragment_={};vertexLightsUsed_=0;
        fragmentLightMode_=-1;invalidateView();invalidateLights();
    }
    void invalidateView() noexcept { vertexViewDirty_=fragmentViewDirty_=true; }
    void invalidateLights() noexcept { fragmentLightsDirty_=true; }
    const VertexUniforms& vertex(const DrawCall& call,const Mat4& viewProj,const Vec3& eye) noexcept {
        auto& vu=vertex_;
        if(!reuse_) vu={};
        auto put = [](float *out, const auto &in) { std::copy(in.begin(), in.end(), out); };
        if(!reuse_||vertexViewDirty_){
            put(vu.viewProj,viewProj);
            put(vu.eye,eye);
            vertexViewDirty_=false;
        }
        put(vu.model, call.model);
        put(vu.ambient, call.ambientLight);
        vu.ambient[3]=0;
        put(vu.directed, call.directedLight);
        put(vu.lightDir, call.lightDirection);
        vu.vlParams[0] = float(call.rgbSource == gfx::ColorSource::kLighting ? call.vertexLightCount : 0);
        vu.vlParams[1] = call.vertexLightScale;
        vu.vlParams[2] = call.specular;
        vu.vlParams[3] = call.surfaceLighting ? 1.0f : 0.0f;
        const int count=std::clamp(call.vertexLightCount,0,gfx::kMaxVertexLights);
        if(reuse_) for(int i=count;i<vertexLightsUsed_;++i){
            std::fill_n(vu.vlPos[i],4,0.f);std::fill_n(vu.vlColor[i],4,0.f);
        }
        vertexLightsUsed_=count;
        for (int i = 0; i < count; ++i) {
            const gfx::VertexLight &l = call.vertexLights[size_t(i)];
            put(vu.vlPos[i], l.position);
            vu.vlPos[i][3] = l.radius;
            put(vu.vlColor[i], l.color);
            vu.vlColor[i][3] = l.cylinder ? 1.0f : 0.0f;
        }
        if (call.rgbSource == gfx::ColorSource::kShadow) {
            put(vu.ambient, call.shadowLight);
            vu.ambient[3] = call.shadowReach;
            vu.directed[0] = call.shadowStrength;
            vu.directed[1] = call.shadowMax;
        }
        vu.eye[3] = call.time;
        put(vu.preRow0, call.preRow0);
        put(vu.preRow1, call.preRow1);
        put(vu.postRow0, call.postRow0);
        put(vu.postRow1, call.postRow1);
        vu.turb[0] = call.turbAmplitude;
        vu.turb[1] = call.turbPhase;
        put(vu.texVec0, call.texVector0);
        put(vu.texVec1, call.texVector1);
        put(vu.color, call.color);
        vu.mode[0] = float(call.texGen);
        vu.mode[1] = float(call.rgbSource);
        vu.mode[2] = float(call.alphaSource);
        vu.mode[3] = call.fogByViewDepth ? -call.fogDistance : call.fogDistance;
        vu.mode2[0] = call.followCamera ? 1.0f : 0.0f;
        vu.mode2[1] = call.backLerp;
        vu.mode2[2] = call.fogDepth;
        vu.mode2[3] = call.tableFogFromDepth ? 1.0f : 0.0f;
        put(vu.fogPlane, call.fogPlane);
        for (size_t k = 0; k < 2; ++k) {
            put(vu.fillColor[k], call.fillLight[k]);
            put(vu.fillDir[k], call.fillDirection[k]);
        }
        put(vu.matAmbient, call.materialAmbient);
        vu.matAmbient[3] = call.materialLit ? 1.0f : 0.0f;
        put(vu.matEmissive, call.materialEmissive);
        vu.linearFog[0] = call.fogNear;
        vu.linearFog[1] = call.fogFar;
        vu.linearFog[2] = call.screenDepth ? 1.0f : 0.0f;
        vu.linearFog[3] = call.specularFromNormal ? 1.0f : 0.0f;
        for (size_t i = 0; i < call.deforms.size(); ++i) {
            const gfx::Deform &d = call.deforms[i];
            DeformUniforms &u = vu.deforms[i];
            u.a[0] = float(d.type);
            u.a[1] = float(d.wave.func);
            u.a[2] = d.wave.base;
            u.a[3] = d.wave.amplitude;
            u.b[0] = d.wave.phase;
            u.b[1] = d.wave.frequency;
            u.b[2] = d.spread;
            if (d.type == gfx::Deform::Type::kBulge) {
                u.c[0] = d.width;
                u.c[1] = d.height;
                u.c[2] = d.speed;
            } else {
                put(u.c, d.vector);
            }
        }
        return vertex_;
    }
    const FragmentUniforms& fragment(const DrawCall& call,const Vec3& eye,
        const std::vector<DynamicLight>& lights,const std::vector<DynamicLight>& volumes,
        TextureId frameTexture,float gamma,FrameColorMode frameColorMode,float blendSrc,float blendDst) noexcept {
        auto& fu=fragment_;
        if(!reuse_) fu={};
        else {fu.params[1]=0;fu.params[2]=0;}
        fu.params[0] = float(call.state.alphaTest);
        fu.params[3] = call.fogDepth > 0 ? 1.0f : 0.0f;
        fu.blend[0] = blendSrc;
        fu.blend[1] = blendDst;
        fu.blend[2] = float(call.alphaFunc);
        fu.blend[3] = std::floor(std::clamp(call.alphaRef, 0.0f, 1.0f) * 255 + 0.5f);
        std::copy(call.tableFogColor.begin(), call.tableFogColor.end(), fu.fog);
        fu.fog[3] = call.vertexFog ? -1.0f : call.tableFog;
        std::copy(call.fogColor.begin(), call.fogColor.end(), fu.linearFogColor);
        fu.atmosphere[0] = call.fogDensity;
        fu.atmosphere[1] = call.fogNear;
        fu.atmosphere[2] = call.fogOverlay ? 1.0f : 0.0f;
        if(!reuse_||fragmentViewDirty_){
            std::copy(eye.begin(),eye.end(),fu.lightCount+1);
            fragmentViewDirty_=false;
        }
        if (call.texture == frameTexture) {
            fu.params[1] = 2; // final frame processing
            fu.params[2] = 1.0f / gamma;
            fu.params[3] = float(frameColorMode);
        }
        // Mode precedence is identical to the original packing path.
        const int mode=call.volumeLights?2:(call.dynamicLights||call.dynamicLightsTextured?1:0);
        if(mode==2)fu.params[1]=4;
        else if(mode==1)fu.params[1]=call.dynamicLightsTextured?3:1;
        // All unused lanes and entries remain zero, including the alpha/fog
        // lane when transitioning from volume to ordinary dynamic lights.
        if(!reuse_||fragmentLightsDirty_||mode!=fragmentLightMode_){
            if(reuse_){
                fu.lightCount[0]=0;
                for(auto& row:fu.lightPos)std::fill_n(row,4,0.f);
                for(auto& row:fu.lightColor)std::fill_n(row,4,0.f);
            }
            if(mode!=0){
                const auto& source=mode==2?volumes:lights;
                const auto count=std::min(source.size(),size_t(gfx::kMaxDynamicLights));
                fu.lightCount[0]=float(count);
                for(size_t i=0;i<count;++i){
                    std::copy(source[i].origin.begin(),source[i].origin.end(),fu.lightPos[i]);
                    fu.lightPos[i][3]=source[i].radius;
                    std::copy(source[i].color.begin(),source[i].color.end(),fu.lightColor[i]);
                    if(mode==2)fu.lightColor[i][3]=source[i].fog;
                }
            }
            fragmentLightsDirty_=false;
            fragmentLightMode_=mode;
        }
        return fragment_;
    }
private:
    bool reuse_=false,vertexViewDirty_=true,fragmentViewDirty_=true,fragmentLightsDirty_=true;
    int vertexLightsUsed_=0,fragmentLightMode_=-1;
    VertexUniforms vertex_{};
    FragmentUniforms fragment_{};
};
}
