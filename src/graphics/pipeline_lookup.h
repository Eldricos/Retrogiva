// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::gfx {
// Non-owning, bounded direct-mapped front cache. Full key comparison makes
// collisions harmless; valid is independent of the handle (nullptr is a hit).
// Clear before the owning pipeline map releases or replaces any handles.
template<class Handle>
class RecentPipelineLookup {
public:
    static constexpr std::size_t capacity=32;
    bool find(uint32_t key,Handle& out) const noexcept {
        const auto& e=entries_[slot(key)];
        if(!e.valid||e.key!=key)return false;
        out=e.handle;return true;
    }
    void remember(uint32_t key,Handle handle) noexcept {
        entries_[slot(key)]={key,handle,true};
    }
    void clear() noexcept { entries_={}; }
private:
    static constexpr std::size_t slot(uint32_t key) noexcept {
        // Multiplicative mixing uses high bits, not just the blend fields.
        return (key*uint32_t(0x9e3779b1u))>>27;
    }
    struct Entry {uint32_t key=0;Handle handle{};bool valid=false;};
    std::array<Entry,capacity> entries_{};
};
}
