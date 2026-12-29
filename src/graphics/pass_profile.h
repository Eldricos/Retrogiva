// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace reluva::gfx {
// Diagnostic semantic labels, independent of the actual graphics state.
// Untagged producers remain Other; labels never affect rendering.
enum class MaterialPass : uint8_t { other, opaqueBase, cutoutBase, translucentBase, additiveBase, lightmap, localLight, environment, emissive, fogOverlay, count };
inline constexpr std::size_t materialPassCount=static_cast<std::size_t>(MaterialPass::count);
inline constexpr std::array<const char*,materialPassCount> materialPassNames{
    "Other", "OpaqueBase", "CutoutBase", "TranslucentBase", "AdditiveBase", "Lightmap", "LocalLight", "Environment", "Emissive", "FogOverlay"
};
inline constexpr std::size_t materialPassIndex(MaterialPass pass) noexcept {
    const auto i=static_cast<std::size_t>(pass);
    return i<materialPassCount?i:0;
}
struct PassProfile {
    std::array<uint64_t,materialPassCount> draws{},initialBinds{};
    // Actual SDL pipeline binds between consecutive successful draws in
    // the same render pass. Diagonal entries count same-label changes.
    std::array<std::array<uint64_t,materialPassCount>,materialPassCount> switches{};
    // Each frame's draws and binds must reconcile with the renderer totals.
    bool valid(uint64_t drawCount,uint64_t bindCount) const noexcept {
        auto remainingDraws=drawCount,remainingBinds=bindCount;
        for(std::size_t to=0;to<materialPassCount;++to){
            if(draws[to]>remainingDraws)return false;
            remainingDraws-=draws[to];
            auto incoming=draws[to];
            if(initialBinds[to]>incoming||initialBinds[to]>remainingBinds)return false;
            incoming-=initialBinds[to];remainingBinds-=initialBinds[to];
            for(std::size_t from=0;from<materialPassCount;++from){
                const auto n=switches[from][to];
                if(n>incoming||n>remainingBinds)return false;
                incoming-=n;remainingBinds-=n;
            }
        }
        // Every actual switch must also have a preceding draw of its source type.
        for(std::size_t from=0;from<materialPassCount;++from){
            auto outgoing=draws[from];
            for(auto n:switches[from]){
                if(n>outgoing)return false;
                outgoing-=n;
            }
        }
        return remainingDraws==0&&remainingBinds==0;
    }
    bool add(const PassProfile& p) noexcept {
        auto plus=[](uint64_t& a,uint64_t b){
            if(b>std::numeric_limits<uint64_t>::max()-a)return false;
            a+=b;return true;
        };
        for(std::size_t i=0;i<materialPassCount;++i){
            if(!plus(draws[i],p.draws[i])||!plus(initialBinds[i],p.initialBinds[i]))return false;
            for(std::size_t j=0;j<materialPassCount;++j)
                if(!plus(switches[i][j],p.switches[i][j]))return false;
        }
        return true;
    }
};
// Previous successful draw, not previous attempted or bound draw.
// First binds in a pass are not transitions from a different pass.
class PassObserver {
public:
    void reset() noexcept { previous_=materialPassCount; }
    void observe(PassProfile& p,MaterialPass pass,bool bound) noexcept {
        const auto i=materialPassIndex(pass);
        ++p.draws[i];
        if(bound){
            if(previous_==materialPassCount)++p.initialBinds[i];
            else ++p.switches[previous_][i];
        }
        previous_=i;
    }
private:
    std::size_t previous_=materialPassCount;
};
}
