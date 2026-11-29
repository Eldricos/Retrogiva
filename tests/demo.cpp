// SPDX-License-Identifier: GPL-3.0-or-later
#include "demo/scene.h"
#include "audio/mixer.h"
#include "graphics/retro.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace retrogiva::demo;
void check(bool b,const char *m){if(!b)throw std::runtime_error(m);}
void geometry(){
    for(auto m:{room(),cube()}){
        check(m.vertices.size()==24&&m.indices.size()==36,"mesh size");
        for(size_t i=0;i<m.indices.size();i+=3){
            for(int k=0;k<3;++k)check(m.indices[i+k]<m.vertices.size(),"index range");
            auto &a=m.vertices[m.indices[i]],&b=m.vertices[m.indices[i+1]],&c=m.vertices[m.indices[i+2]];
            float x=b.pos[0]-a.pos[0],y=b.pos[1]-a.pos[1],z=b.pos[2]-a.pos[2];
            float u=c.pos[0]-a.pos[0],v=c.pos[1]-a.pos[1],w=c.pos[2]-a.pos[2];
            check((y*w-z*v)*a.normal[0]+(z*u-x*w)*a.normal[1]+(x*v-y*u)*a.normal[2]>0,"winding");
        }
    }
}
void textures(){auto a=texture(false),b=texture(true);check(a.size()==16384&&b.size()==a.size()&&a!=b,"texture dimensions");
    for(size_t i=3;i<a.size();i+=4)check(a[i]==255&&b[i]==255,"opaque");
    check(a==texture(false),"deterministic");}
void camera(){Camera c;auto p=reluva::gfx::transformPoint(c.viewProjection(4.f/3),{0,1.6f,0});check(std::abs(p[0])<1e-5f&&std::abs(p[1])<1e-5f&&p[2]>0&&p[2]<1,"initial view");
    c.move(1,0,0.1f);check(std::abs(c.eye[2]-3.7f)<1e-5f,"movement");
    c.turn(0,100);check(c.pitch<=1.45f,"pitch clamp");
    for(int i=0;i<100;++i)c.move(1,0,0.1f);check(c.eye[2]>=-5.5f,"room bounds");
    auto m=cubeModel(0);check(m[13]==1.4f&&m[0]==1,"cube transform");}
void audio(){auto s=tone();check(s.channels==1&&s.rate==22050&&s.samples.size()==22050&&s.samples.front()==0,"tone");
    bool nonzero=false;for(auto x:s.samples){check(std::abs(int(x))<=9000,"amplitude");nonzero|=x!=0;}check(nonzero,"audible");}
void diagnostics(){
    auto m=diagnosticMesh();
    check(m.vertices.size()==16&&m.indices.size()==24,"diagnostic geometry");
    for(size_t i=0;i<m.indices.size();i+=3){
        auto &a=m.vertices.at(m.indices[i]),&b=m.vertices.at(m.indices[i+1]),&c=m.vertices.at(m.indices[i+2]);
        float x=b.pos[0]-a.pos[0],y=b.pos[1]-a.pos[1],z=b.pos[2]-a.pos[2];
        float u=c.pos[0]-a.pos[0],v=c.pos[1]-a.pos[1],w=c.pos[2]-a.pos[2];
        check((y*w-z*v)*a.normal[0]+(z*u-x*w)*a.normal[1]+(x*v-y*u)*a.normal[2]>0,"diagnostic winding");
    }
    check(m.vertices[0].normal[2]==1&&m.vertices[12].normal[2]==-1,"opposite faces");
    auto ramp=diagnosticTexture(false),checker=diagnosticTexture(true);
    check(ramp.size()==256*256*4&&checker.size()==ramp.size(),"diagnostic dimensions");
    check(ramp[0]==0&&ramp[ramp.size()-4]==255&&checker[0]==0&&checker[8]==255,"diagnostic pattern");
    auto quantized=ramp;
    check(retrogiva::retro::quantize(quantized,256,256,retrogiva::retro::ColorMode::rgb565)&&quantized!=ramp,"ramp quantization");
}
void toneMixer(){
    using namespace reluva::audio;
    Mixer mixer(44100);
    auto h=mixer.play(std::make_shared<Sound>(tone()),SoundType::kEffects);
    check(h!=0,"tone accepted");
    std::vector<int16_t> samples(44100*2);
    mixer.mix(samples.data(),44100);
    int peak=0;size_t nonzero=0;
    for(auto v:samples){peak=std::max(peak,std::abs(int(v)));if(v)++nonzero;}
    check(peak>8000&&peak<=9000&&nonzero>80000,"tone mixer output");
    mixer.mix(samples.data(),44100);
    check(!mixer.isPlaying(h)&&std::all_of(samples.begin(),samples.end(),[](int16_t v){return v==0;}),"tone ends");
}
int main(int argc,char **argv){try{if(argc!=2)return 2;std::string_view t=argv[1];
    if(t=="geometry")geometry();else if(t=="textures")textures();else if(t=="camera")camera();else if(t=="audio")audio();else if(t=="diagnostics")diagnostics();else if(t=="toneMixer")toneMixer();else return 2;
    return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
