// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "graphics/pass_profile.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>
namespace retrogiva::benchmark {
struct Options {
    bool visibility=false,sweep=false,reuseQueue=true,pipelineFastPath=true,samplerReuse=false,uniformReuse=false,passScheduling=false;
    int width=640,height=480;
    unsigned warmup=10,seconds=30;
    std::filesystem::path output;
};
bool parse(std::span<const std::string_view>,Options&,std::string&);
struct Sample {
    double frameMs=0,queueMs=0,endFrameMs=0,fenceWaitMs=0,renderPresentMs=0;
    size_t draws=0,nodes=0,rooms=0;
    double elapsedMs=0,yaw=0;
    double visibilityMs=0,maskMs=0,sceneDrawMs=0,extraDrawMs=0,submitMs=0;
    double lightingMs=0,materialMs=0,orderingMs=0;
    double beginFrameMs=0,drawPrepareMs=0,drawFlushMs=0,drawPipelineMs=0,drawBindingMs=0,uniformPackMs=0,uniformPushMs=0,drawEncodeMs=0;
    uint64_t pipelineLookups=0,pipelineFastHits=0,pipelineMapHits=0,pipelineCreates=0,pipelineBinds=0;
    uint64_t vertexBinds=0,vertexRepeatSamePipeline=0,vertexRepeatAcrossPipeline=0;
    uint64_t indexBinds=0,indexRepeatSamePipeline=0,indexRepeatAcrossPipeline=0;
    uint64_t paletteBinds=0,paletteRepeatSamePipeline=0,paletteRepeatAcrossPipeline=0;
    uint64_t samplerBinds=0,samplerRepeatSamePipeline=0,samplerRepeatAcrossPipeline=0;
    uint64_t samplerSkipSamePipeline=0,samplerSkipAcrossPipeline=0;
    reluva::gfx::PassProfile materialPasses{};
    uint64_t scheduleEligibleGroups=0,scheduleGroupedGroups=0,scheduleBatches=0,scheduleGroupedDraws=0;
};
struct Summary {
    size_t frames=0;
    double totalMs=0,fps=0,meanMs=0,p50Ms=0,p95Ms=0,p99Ms=0,maxMs=0,low1Fps=0;
    double meanVisibilityMs=0,meanMaskMs=0,meanSceneDrawMs=0,meanExtraDrawMs=0,meanSubmitMs=0;
    double meanLightingMs=0,meanMaterialMs=0,meanOrderingMs=0;
    double meanBeginFrameMs=0,meanDrawPrepareMs=0,meanDrawFlushMs=0,meanDrawPipelineMs=0,meanDrawBindingMs=0,meanUniformPackMs=0,meanUniformPushMs=0,meanDrawEncodeMs=0;
    uint64_t totalPipelineLookups=0,totalPipelineFastHits=0,totalPipelineMapHits=0,totalPipelineCreates=0,totalPipelineBinds=0;
    uint64_t totalVertexBinds=0,totalVertexRepeatSamePipeline=0,totalVertexRepeatAcrossPipeline=0;
    uint64_t totalIndexBinds=0,totalIndexRepeatSamePipeline=0,totalIndexRepeatAcrossPipeline=0;
    uint64_t totalPaletteBinds=0,totalPaletteRepeatSamePipeline=0,totalPaletteRepeatAcrossPipeline=0;
    uint64_t totalSamplerBinds=0,totalSamplerRepeatSamePipeline=0,totalSamplerRepeatAcrossPipeline=0;
    uint64_t totalSamplerSkipSamePipeline=0,totalSamplerSkipAcrossPipeline=0;
    reluva::gfx::PassProfile totalMaterialPasses{};
    uint64_t totalScheduleEligibleGroups=0,totalScheduleGroupedGroups=0,totalScheduleBatches=0,totalScheduleGroupedDraws=0;
};
constexpr size_t maxSamples=1000000;
bool summarize(std::span<const Sample>,Summary&);
double sweepYaw(double seconds);
struct RunInfo {
    std::string scene,avatar,gpu,platform,presentation,sceneFingerprint,avatarFingerprint;
    int cpuThreads=0,ramMiB=0,windowWidth=0,windowHeight=0;
    bool audio=false;
    double wallMs=0;
};
bool metadata(std::ostream&,const Options&,const RunInfo&,const Summary&);
bool writeMetadata(const Options&,const RunInfo&,const Summary&,std::string&);
bool csv(std::ostream&,std::span<const Sample>);
bool write(const std::filesystem::path&,std::span<const Sample>,std::string&);
}
