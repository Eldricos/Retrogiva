// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/gfx3d.h"
#include <span>
namespace retrogiva::particles {
using namespace reluva::gfx;
constexpr size_t maxParticles=4096,maxEmitters=64;
constexpr double tickSeconds=1./120.;
enum class Mode { alpha, additive };
struct Style {
    Vec3 velocity{},spread{},acceleration{};
    float lifetime=1,sizeStart=.1f,sizeEnd=.1f;
    std::array<uint8_t,4> colorStart{255,255,255,255},colorEnd{255,255,255,0};
    Mode mode=Mode::alpha;
};
struct Particle {
    Vec3 position{},velocity{};
    Style style;
    unsigned ageTicks=0,lifetimeTicks=1;
};
struct Emitter {
    Vec3 position{};
    Style style;
    double rate=0;
    bool enabled=true;
};
struct Stats {uint64_t spawned=0,expired=0,dropped=0,ticks=0;};
bool valid(const Style&);
class Pool {
public:
    explicit Pool(size_t capacity=1024,uint32_t seed=1);
    void reset(uint32_t seed=1);
    bool addEmitter(const Emitter&,size_t& id);
    bool enable(size_t id,bool enabled);
    bool burst(const Vec3&,const Style&,size_t count);
    bool advance(double dt);
    std::span<const Particle> live()const{return particles_;}
    const Stats& stats()const{return stats_;}
    size_t capacity()const{return capacity_;}
private:
    struct Source {Emitter emitter;double credit=0;};
    size_t capacity_;
    uint32_t random_;
    double remainder_=0;
    std::vector<Particle> particles_;
    std::vector<Source> emitters_;
    Stats stats_;
    float randomUnit();
    void spawn(const Vec3&,const Style&,size_t);
    void tick();
};
// CPU billboard builder: globally sorted within the alpha batch; additive
// drawn after alpha. No GPU dependencies in simulation or geometry generation.
struct Batch {std::vector<Vertex> vertices;size_t count=0;};
struct Geometry {Batch alpha,additive;};
bool build(std::span<const Particle>,const Vec3& eye,const Vec3& forward,Geometry&);
std::vector<uint32_t> quadIndices(size_t capacity);
std::vector<uint8_t> sprite();
class Renderer {
public:
    explicit Renderer(Renderer3D& r):r_(r){}
    ~Renderer(){clear();}
    Renderer(const Renderer&)=delete;
    Renderer& operator=(const Renderer&)=delete;
    bool init(size_t capacity,std::string& error);
    bool update(std::span<const Particle>,const Vec3& eye,const Vec3& forward,std::vector<DrawCall>&,std::string&);
    void clear();
private:
    Renderer3D& r_;
    MeshId alpha_=0,additive_=0;
    TextureId texture_=0;
    size_t capacity_=0;
    Geometry geometry_;
};
bool validate(std::string& error);
}
