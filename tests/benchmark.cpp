// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewer/benchmark.h"
#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
using namespace retrogiva::benchmark;
int main(){
    Options o;std::string error;
    const std::string_view good[]={"800x600","on","10","30","result.csv"};
    if(!parse(good,o,error)||o.width!=800||o.height!=600||!o.visibility||o.warmup!=10||o.seconds!=30)return 1;
    const std::string_view bad[]={"640x480","off","0","0","result.csv"};
    if(parse(bad,o,error)||o.width!=800)return 2;
    const std::string_view overflow[]={"640x480","off","99999999999999999","30","result.csv"};
    if(parse(overflow,o,error))return 3;
    std::vector<Sample> samples(100);
    for(size_t i=0;i<100;++i)samples[i].frameMs=double(i+1);
    Summary s;
    if(!summarize(samples,s)||s.frames!=100||s.totalMs!=5050||s.meanMs!=50.5||s.p50Ms!=50||s.p95Ms!=95||s.p99Ms!=99||s.maxMs!=100||s.low1Fps!=10||std::abs(s.fps-1000/50.5)>1e-9)return 4;
    std::ostringstream out;if(!csv(out,samples)||!out.str().starts_with("frame,frameMs,queueMs,")||out.str().find("100,100.000000,")==std::string::npos)return 5;
    const std::string_view sweep[]={"640x480","off","0","30","result.csv","sweep"};
    if(!parse(sweep,o,error)||!o.sweep||sweepYaw(0)!=0||sweepYaw(10)!=0||std::abs(sweepYaw(5)-3.141592653589793)>1e-9)return 7;
    RunInfo info;info.wallMs=5100;info.gpu="quote\"slash\\";
    std::ostringstream json;if(!metadata(json,o,info,s)||json.str().find("\"wallFps\"")==std::string::npos||json.str().find("quote\\\"slash\\\\")==std::string::npos)return 8;
    info.wallMs=1;if(metadata(json,o,info,s))return 9;
    samples[0].frameMs=std::numeric_limits<double>::quiet_NaN();
    if(summarize(samples,s)||csv(out,samples)||summarize({},s))return 6;
    std::cout<<"BENCHMARK TEST PASS\n";return 0;
}
