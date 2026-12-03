// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <filesystem>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>
namespace retrogiva::benchmark {
struct Options {
    bool visibility=false;
    int width=640,height=480;
    unsigned warmup=10,seconds=30;
    std::filesystem::path output;
};
bool parse(std::span<const std::string_view>,Options&,std::string&);
struct Sample {
    double frameMs=0,queueMs=0,endFrameMs=0,fenceWaitMs=0,renderPresentMs=0;
    size_t draws=0,nodes=0,rooms=0;
};
struct Summary {
    size_t frames=0;
    double totalMs=0,fps=0,meanMs=0,p50Ms=0,p95Ms=0,p99Ms=0,maxMs=0,low1Fps=0;
};
constexpr size_t maxSamples=1000000;
bool summarize(std::span<const Sample>,Summary&);
bool csv(std::ostream&,std::span<const Sample>);
bool write(const std::filesystem::path&,std::span<const Sample>,std::string&);
}
