// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fragment shader for gfx::Renderer3D draw calls: texture times colour,
// with an optional alpha test, table fog and linear fog; or (params.y) the light the dynamic lights
// cast on the pixel, fading linearly to nothing at each one's radius, alone
// (1) or times the texture (3). Resource sets follow SDL_gpu.h: a fragment
// shader's textures are set 2, its uniform buffers set 3.
#version 450

layout(location = 0) in vec2 inUv;
layout(location = 1) in vec4 inColor;
layout(location = 2) in vec3 inWorld;
layout(location = 3) in vec2 inFog;
layout(location = 4) in float inFogW;
layout(location = 5) in float inLinearFog;
layout(location = 6) in vec3 inSpecular;

layout(location = 0) out vec4 outColor;

layout(set = 2, binding = 0) uniform sampler2D tex;

layout(set = 3, binding = 0) uniform Fragment {
    vec4 params; // x: alpha test (0 none, 1 > 0, 2 < 0.5, 3 >= 0.5, 4 blend.z's), y: dynamic lights instead (1),
                 // times the texture (3), the brightness pass (2, z: 1 / gamma), or volume lights (4),
                 // w: a fog volume pass (1), or final pass colour mode (0/1/2)
    vec4 fog;    // rgb: table fog's colour, w: its value (0 none; DrawCall::tableFog; -1 vertex fog, inFogW)
    vec4 blend;  // x, y: blendOut's factors (y 0: none); z, w: alpha test 4's function (Compare) and
                 // reference (0-255)
    vec4 lightCount; // x; yzw: the camera, for volume lights
    vec4 lightPos[16]; // xyz, w: radius
    vec4 lightColor[16];
    vec4 linearFogColor; // rgb: what the linear fog mixes towards (DrawCall::fogColor)
    vec4 atmosphere; // x density, y near distance, z fog overlay
};

vec3 dynamicLight() {
    vec3 sum = vec3(0.0);
    int n = int(lightCount.x + 0.5);
    for (int i = 0; i < n; ++i) {
        float d = distance(inWorld, lightPos[i].xyz);
        sum += lightColor[i].rgb * clamp(1.0 - d / lightPos[i].w, 0.0, 1.0);
    }
    return sum;
}

// A volume light's glow between the camera and the pixel: the sphere's
// density (1 - (d / r)^2) along the line, 1 straight through it all.
float volumeGlow(vec3 eye, vec3 at, vec4 l) {
    vec3 r = at - eye;
    float len = length(r);
    if (len <= 0.0 || l.w <= 0.0)
        return 0.0;
    vec3 u = r / len, c = l.xyz - eye;
    float along = dot(c, u), r2 = l.w * l.w, b2 = dot(c, c) - along * along;
    if (b2 >= r2)
        return 0.0;
    float half_ = sqrt(r2 - b2);
    float s1 = max(0.0, along - half_) - along, s2 = min(len, along + half_) - along;
    if (s2 <= s1)
        return 0.0;
    return ((s2 - s1) * (1.0 - b2 / r2) - (s2 * s2 * s2 - s1 * s1 * s1) / (3.0 * r2)) * 3.0 / (4.0 * l.w);
}

// A blend the pipeline does as (one, one minus source alpha), for fewer
// pipelines (blend.y > 0): the source's factor applied here (blend.x: 0
// zero, 1 one, 2 its alpha), and the destination's as one minus the alpha
// put out (blend.y: 1 zero, 2 one, 3 one minus the source's alpha).
// Direct3D's comparisons (gfx::Compare): a against b.
bool compare(int func, float a, float b) {
    if (func == 0) return false;
    if (func == 1) return a < b;
    if (func == 2) return a == b;
    if (func == 3) return a <= b;
    if (func == 4) return a > b;
    if (func == 5) return a != b;
    if (func == 6) return a >= b;
    return true;
}

vec4 blendOut(vec4 c) {
    int d = int(blend.y + 0.5);
    if (d == 0)
        return c;
    int s = int(blend.x + 0.5);
    float fs = s == 0 ? 0.0 : (s == 1 ? 1.0 : c.a);
    float fd = d == 1 ? 0.0 : (d == 2 ? 1.0 : 1.0 - c.a);
    return vec4(c.rgb * fs, 1.0 - fd);
}

void main() {
    if (params.y > 3.5) {
        // The volume lights' glow and fog, blended over drawn geometry.
        vec3 sum = vec3(0.0);
        float hidden = 0.0;
        int n = int(lightCount.x + 0.5);
        for (int i = 0; i < n; ++i) {
            float g = volumeGlow(lightCount.yzw, inWorld, lightPos[i]);
            sum += lightColor[i].rgb * g;
            hidden += lightColor[i].a * g;
        }
        outColor = blendOut(vec4(sum, min(hidden, 1.0)));
        return;
    }
    if (params.y > 2.5) {
        // The texture times the dynamic lights' light, alpha tested.
        vec4 t = texture(tex, inUv);
        int test = int(params.x + 0.5);
        if ((test == 1 && t.a <= 0.0) || (test == 2 && t.a >= 0.5) || (test == 3 && t.a < 0.5))
            discard;
        outColor = blendOut(vec4(t.rgb * dynamicLight(), 1.0));
        return;
    }
    if (params.y > 1.5) {
        // Final frame: gamma first, then optional RGB565 in framebuffer pixels.
        // Integer-level arithmetic matches graphics/retro.cpp at gamma 1.
        // texelFetch avoids filtering the resolved scene during this 1:1 pass.
        ivec2 pixel = ivec2(gl_FragCoord.xy);
        vec3 rgb = pow(texelFetch(tex, pixel, 0).rgb, vec3(params.z));
        int mode = int(params.w + 0.5);
        if (mode != 0) {
            const int bayer[16] = int[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);
            ivec3 value = ivec3(floor(clamp(rgb, 0.0, 1.0) * 255.0 + 0.5));
            ivec3 levels = ivec3(31,63,31);
            int threshold = bayer[(pixel.y & 3) * 4 + (pixel.x & 3)];
            ivec3 q = mode == 2 ? (value * levels * 32 + (31 - 2 * threshold) * 255) / (255 * 32)
                               : (value * levels + 127) / 255;
            ivec3 expanded = (q * 255 + levels / 2) / levels;
            rgb = vec3(expanded) / 255.0;
        }
        outColor = vec4(rgb, 1.0);
        return;
    }
    if (params.y > 0.5) {
        outColor = blendOut(vec4(dynamicLight(), 1.0));
        return;
    }
    if (params.w > 0.5) {
        // A fog volume: thickening with the square root of the depth.
        outColor = vec4(inColor.rgb, sqrt(clamp(inFog.x * inFog.y, 0.0, 1.0)));
        return;
    }
    vec4 c = texture(tex, inUv) * inColor;
    c.rgb = min(c.rgb + inSpecular, vec3(1.0));
    int test = int(params.x + 0.5);
    if ((test == 1 && c.a <= 0.0) || (test == 2 && c.a >= 0.5) || (test == 3 && c.a < 0.5) ||
        (test == 4 && !compare(int(blend.z + 0.5), floor(c.a * 255.0 + 0.5), blend.w)))
        discard;
    if (fog.w < 0.0)
        c.rgb = mix(fog.rgb, c.rgb, clamp(inFogW, 0.0, 1.0));
    else if (fog.w > 0.0) {
        float d = 1.0 / fog.w;
        float f = clamp((1.0 - exp(-d * inFogW)) / (1.0 - exp(-d * 52428.8)), 0.0, 1.0);
        c.rgb = mix(c.rgb, fog.rgb, f);
    }
    float amount = inLinearFog;
    if (atmosphere.x > 0.0)
        amount = clamp(1.0 - exp(-atmosphere.x * max(0.0, distance(inWorld, lightCount.yzw) - atmosphere.y)), 0.0, 1.0);
    if (atmosphere.z > 0.5) {
        outColor = blendOut(vec4(linearFogColor.rgb, amount));
        return;
    }
    c.rgb = mix(c.rgb, linearFogColor.rgb, amount);
    outColor = blendOut(c);
}
