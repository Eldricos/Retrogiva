// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/benchmark.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
namespace retrogiva::benchmark {
bool parse(std::span<const std::string_view> args,Options& out,std::string& error){
    Options o;
    auto fail=[&](const char* message){error=message;return false;};
    if(args.size()!=5)return fail("Expected resolution, visibility, warmup seconds, measured seconds, CSV path");
    if(args[0]=="640x480"){}else if(args[0]=="800x600"){o.width=800;o.height=600;}else return fail("Invalid benchmark resolution");
    if(args[1]=="on")o.visibility=true;else if(args[1]!="off")return fail("Invalid benchmark visibility");
    auto number=[](std::string_view s,unsigned& n){
        if(s.empty())return false;
        const auto result=std::from_chars(s.data(),s.data()+s.size(),n);
        return result.ec==std::errc{}&&result.ptr==s.data()+s.size();
    };
    if(!number(args[2],o.warmup)||o.warmup>60)return fail("Warmup must be 0..60 seconds");
    if(!number(args[3],o.seconds)||o.seconds<1||o.seconds>120)return fail("Measurement must be 1..120 seconds");
    if(args[4].empty())return fail("Missing CSV path");
    o.output=std::filesystem::path(std::string(args[4]));
    if(o.output.extension()!=".csv")return fail("Output must have .csv extension");
    out=std::move(o);error.clear();return true;
}
static bool valid(const Sample& s){
    return std::isfinite(s.frameMs)&&s.frameMs>0&&
        std::isfinite(s.queueMs)&&s.queueMs>=0&&std::isfinite(s.endFrameMs)&&s.endFrameMs>=0&&
        std::isfinite(s.fenceWaitMs)&&s.fenceWaitMs>=0&&std::isfinite(s.renderPresentMs)&&s.renderPresentMs>=0;
}
bool summarize(std::span<const Sample> samples,Summary& out){
    if(samples.empty()||samples.size()>maxSamples)return false;
    Summary s;std::vector<double> times;times.reserve(samples.size());
    for(const auto& f:samples){if(!valid(f))return false;times.push_back(f.frameMs);s.totalMs+=f.frameMs;}
    if(!std::isfinite(s.totalMs))return false;
    std::sort(times.begin(),times.end());
    auto percentile=[&](double p){return times[size_t(std::ceil(p*times.size()))-1];};
    s.frames=times.size();s.meanMs=s.totalMs/s.frames;s.fps=1000/s.meanMs;
    s.p50Ms=percentile(.50);s.p95Ms=percentile(.95);s.p99Ms=percentile(.99);s.maxMs=times.back();
    size_t slow=(s.frames+99)/100;double sum=0;
    for(size_t i=s.frames-slow;i<s.frames;++i)sum+=times[i];
    s.low1Fps=1000/(sum/slow);out=s;return true;
}
bool csv(std::ostream& out,std::span<const Sample> samples){
    if(samples.empty()||samples.size()>maxSamples)return false;
    for(const auto& s:samples)if(!valid(s))return false;
    out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(6);
    out<<"frame,frameMs,queueMs,endFrameMs,fenceWaitMs,renderPresentMs,draws,nodes,rooms\n";
    size_t i=0;for(const auto& s:samples)out<<++i<<','<<s.frameMs<<','<<s.queueMs<<','<<s.endFrameMs<<','<<s.fenceWaitMs<<','<<s.renderPresentMs<<','<<s.draws<<','<<s.nodes<<','<<s.rooms<<'\n';
    return bool(out);
}
bool write(const std::filesystem::path& path,std::span<const Sample> samples,std::string& error){
    std::error_code ec;
    if(std::filesystem::exists(path,ec)||ec){error="Benchmark output already exists or cannot be checked";return false;}
    // Single process, user-selected output. Do not overwrite a preexisting report.
    std::ofstream out(path,std::ios::out|std::ios::binary);
    if(!out){error="Cannot create benchmark CSV";return false;}
    bool ok=csv(out,samples);out.close();
    if(!ok||!out){error="Benchmark CSV write failed (partial output may remain)";return false;}
    error.clear();return true;
}
}
