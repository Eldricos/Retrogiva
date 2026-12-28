// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace reluva::gfx {
// Diagnostic history of actual binding calls. Equal keys describe repeated
// API arguments, NOT proof that a bind can be skipped on every SDL backend.
enum class BindingRepeat { changed, samePipeline, acrossPipeline };
template<class Key>
class BindingObservation {
public:
    BindingRepeat observe(const Key& key) noexcept {
        const auto result=valid_&&key_==key
            ? (pipelineChanged_?BindingRepeat::acrossPipeline:BindingRepeat::samePipeline)
            : BindingRepeat::changed;
        key_=key;valid_=true;pipelineChanged_=false;
        return result;
    }
    // Sticky until the next actual bind, even if the old pipeline returns.
    void pipelineChanged() noexcept { pipelineChanged_=true; }
    void clear() noexcept { valid_=false;pipelineChanged_=false;key_={}; }
private:
    Key key_{};
    bool valid_=false,pipelineChanged_=false;
};
template<class Key>
void countBinding(BindingObservation<Key>& history,const Key& key,
                  uint64_t& calls,uint64_t& same,uint64_t& across) noexcept {
    ++calls;
    switch(history.observe(key)){
    case BindingRepeat::samePipeline: ++same; break;
    case BindingRepeat::acrossPipeline: ++across; break;
    case BindingRepeat::changed: break;
    }
}
}
