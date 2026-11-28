// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio/mixer.h"
#include "audio/wav.h"
#include "audio/decode.h"
#include "audio/compressed.h"
#include "audio/mp3.h"
#include "common/headless_system.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace reluva;
using namespace reluva::audio;
namespace {
void check(bool ok,const char *msg){if(!ok)throw std::runtime_error(msg);}
std::shared_ptr<Sound> sound(std::vector<int16_t> samples,int rate=8000,int channels=1){
    auto s=std::make_shared<Sound>();s->rate=rate;s->channels=channels;s->format=1;s->samples=std::move(samples);return s;
}
void wav(){
    auto s=sound({-32768,32767,0,1234,-456,789},8000,2);
    Sound out;auto bytes=encodePcmWav(*s);
    check(!decodeWav(bytes,out)&&out.rate==8000&&out.channels==2&&out.samples==s->samples,"PCM WAV round trip");
    bytes.resize(10);check(bool(decodeWav(bytes,out)),"truncated WAV");
}
void decode(){
    Sound out;auto s=sound({123,-456,789});
    check(!decodeSound(encodePcmWav(*s),out)&&out.samples==s->samples,"WAV dispatch");
    check(bool(decodeSound(std::vector<uint8_t>(64,0),out)),"invalid MP3");
    check(bool(decodeVorbis(std::vector<uint8_t>(64,0),out)),"invalid Vorbis");
    check(bool(decodeFlac(std::vector<uint8_t>(64,0),out)),"invalid FLAC");
    check(std::string_view(formatName(kFormatVorbis))=="Ogg Vorbis","format name");
}
void streams(){
    RawStream raw({0,128,255},RawStream::Format::kU8,8000,false,2);
    int16_t out[8]{};
    check(raw.read(out,8)==6&&raw.ended(),"raw loops");
    check(out[0]==-32768&&out[1]==0&&out[2]==32512&&out[3]==-32768,"unsigned PCM");
    RawStream be({0x12,0x34,0xff,0xfe},RawStream::Format::kS16BE,8000);
    check(be.read(out,2)==2&&out[0]==0x1234&&out[1]==-2,"big endian PCM");
    QueuingStream q(8000,false);q.queue({123,456});
    check(q.queued()==2&&q.read(out,4)==4&&out[0]==123&&out[1]==456&&out[2]==0&&!q.ended(),"queue underrun");
    q.finish();check(q.ended()&&q.read(out,4)==0,"queue finish");
}
void mixer(){
    Mixer m(8000);int16_t out[8]{};
    auto s=sound({1000,-2000,3000,-4000});
    auto h=m.play(s,SoundType::kEffects);check(h!=kNoSound,"play");
    m.mix(out,4);check(out[0]==1000&&out[1]==1000&&out[2]==-2000&&out[3]==-2000,"mono stereo");
    m.mix(out,4);check(!m.isPlaying(h)&&std::all_of(out,out+8,[](int16_t x){return x==0;}),"finished silence");
    auto loud=sound({25000,25000,25000,25000});
    m.play(loud,SoundType::kEffects);m.play(loud,SoundType::kEffects);
    m.mix(out,4);check(out[0]==32767&&out[1]==32767,"mix saturation");
}
void controls(){
    Mixer m(8000);auto s=sound({2000,2000,2000,2000});
    auto h=m.play(s,SoundType::kEffects,kMaxVolume,-kMaxPan,true);
    int16_t out[4]{};
    m.mix(out,2);check(out[0]==2000&&out[1]==0,"hard left");
    m.setPan(h,kMaxPan);m.setVolume(h,kMaxVolume/2);
    m.mix(out,2);check(out[0]==0&&out[1]==1000,"right and half volume");
    m.setPaused(h,true);auto pos=m.position(h);
    m.mix(out,2);check(out[0]==0&&out[1]==0&&m.position(h)==pos&&m.isPaused(h),"pause");
    m.setPaused(h,false);m.setAllPaused(true);m.mix(out,2);
    check(out[0]==0&&out[1]==0&&m.allPaused(),"global pause");
    m.setAllPaused(false);m.stopType(SoundType::kEffects);check(!m.isPlaying(h),"stop type");
}
void resampling(){
    Mixer m(8000);auto s=sound({0,2000,4000,6000},4000);
    auto h=m.play(s,SoundType::kEffects);int16_t out[8]{};
    m.mix(out,4);check(out[0]==0&&out[2]==1000&&out[4]==2000&&out[6]==3000,"linear interpolation");
    m.seek(h,1);m.setRate(h,2);m.mix(out,2);
    check(out[0]==2000&&out[2]==4000,"seek and rate");
}
void queue(){
    SoundQueue q;q.push(sound({100,200}),11);q.push(sound({300,400}),12);
    int16_t out[10]{};check(q.playing()==11&&q.queued()==2,"queue tags");
    q.read(out,5,8000);
    check(out[0]==100&&out[2]==200&&out[4]==300&&out[6]==400&&out[8]==0,"gapless queue");
    check(q.queued()==0&&q.playing()==-1,"queue drained");
}
void effects(){
    Mixer m(8000);std::vector<int16_t> impulse(128,0);impulse[0]=16000;
    auto h=m.play(sound(impulse),SoundType::kEffects);
    m.setFilter(h,Mixer::Filter::kLowPass,500);
    int16_t out[64]{};m.mix(out,32);
    check(out[0]>0&&out[0]<16000&&out[2]!=0,"low pass impulse");
    m.setFilter(h,Mixer::Filter::kNone,500);
    m.setMuffle(h,0.5f);Mixer::Reverb rv;rv.mix=0.3f;rv.seconds=1;rv.tail=0.1f;
    m.setReverb(h,rv);m.mix(out,32);m.stopAll();
    check(!m.isPlaying(h),"effects lifecycle");
}
void headless(){
    HeadlessSystem sys;Mixer m(8000);
    check(bool(startMixerOutput(sys,m)),"headless output unavailable");
    check(!sys.initGraphics(320,240,PixelFormat::kRGBA32)&&sys.width()==320,"headless graphics");
    sys.delayMillis(25);check(sys.getMillis()==25,"headless clock");
    check(surroundFromSetting("passive")==Surround::kPassive,"surround setting");
}
}
int main(int argc,char **argv){
    try{
        if(argc!=2)return 2;std::string_view t=argv[1];
        if(t=="wav")wav();else if(t=="decode")decode();else if(t=="streams")streams();
        else if(t=="mixer")mixer();else if(t=="controls")controls();else if(t=="resampling")resampling();
        else if(t=="queue")queue();else if(t=="effects")effects();else if(t=="headless")headless();else return 2;
        return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
