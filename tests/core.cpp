// SPDX-License-Identifier: GPL-3.0-or-later
#include "common/bytes.h"
#include "common/config.h"
#include "common/fs.h"
#include "common/log.h"
#include "common/md5.h"
#include "common/serializer.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/types.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace reluva;
namespace {
void check(bool ok, const char *message) { if (!ok) throw std::runtime_error(message); }
struct Temp {
    std::filesystem::path path;
    Temp() {
        auto base = std::filesystem::temp_directory_path();
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int i=0;i<100;++i) {
            path=base/("retrogiva-core-"+std::to_string(stamp)+"-"+std::to_string(i));
            if (std::filesystem::create_directory(path)) return;
        }
        throw std::runtime_error("cannot create temp directory");
    }
    ~Temp() { std::error_code ec; std::filesystem::remove_all(path,ec); }
};
void bytes() {
    uint8_t b[9]{};
    writeLE32(b+1,0x89abcdefu);
    check(readLE32(b+1)==0x89abcdefu && b[1]==0xef && b[4]==0x89,"LE32 unaligned");
    writeBE32(b+1,0x12345678u);
    check(readBE32(b+1)==0x12345678u && readBE16(b+1)==0x1234,"BE32");
    writeLE16(b+1,0xabcd);
    check(readLE16(b+1)==0xabcd,"LE16");
    check(tagLE('R','I','F','F')==0x46464952u,"tagLE");
}
void streams() {
    MemoryWriteStream w;
    w.writeUint16LE(0x1234); w.writeUint32BE(0xabcdef01); w.writeFixedString("hi",4);
    MemoryReadStream r(w.data());
    check(r.readUint16LE()==0x1234 && r.readUint32BE()==0xabcdef01,"stream endian");
    check(r.readFixedString(4)=="hi" && r.pos()==r.size() && !r.eos(),"fixed string");
    check(!r.seek(1,SEEK_END) && r.pos()==r.size(),"invalid seek");
    check(r.readByte()==0 && r.err() && r.eos(),"overread");
    MemoryReadStream lines(std::vector<uint8_t>{'a','\r','\n','b','\r','c','\n'});
    check(lines.readLine()=="a" && lines.readLine()=="b" && lines.readLine()=="c","line endings");
}
void serializer() {
    MemoryWriteStream w; Serializer save(nullptr,&w);
    int16_t n=-123; uint64_t big=0xfedcba9876543210ULL; bool flag=true;
    std::string s="keycard"; std::vector<uint32_t> v{1,42,999};
    auto sync=[](Serializer &ser,uint32_t &x){ser.syncAsUint32(x);};
    save.syncAsSint16(n); save.syncAsUint64(big); save.syncAsBool(flag);
    save.syncString(s); save.syncVector(v,sync); save.syncCount(3);
    check(!save.err(),"save");
    MemoryReadStream r(w.data()); Serializer load(&r,nullptr);
    n=0;big=0;flag=false;s.clear();v.clear();
    load.syncAsSint16(n); load.syncAsUint64(big);load.syncAsBool(flag);
    load.syncString(s);load.syncVector(v,sync);load.syncCount(3);
    check(!load.err() && n==-123 && big==0xfedcba9876543210ULL && flag && s=="keycard" && v==std::vector<uint32_t>{1,42,999},"round trip");
    MemoryReadStream bad(std::vector<uint8_t>{0,0,32,0});
    Serializer invalid(&bad,nullptr); invalid.syncString(s); check(invalid.err(),"oversized string");
    MemoryReadStream shortRead(std::vector<uint8_t>{1});
    Serializer truncated(&shortRead,nullptr); truncated.syncAsUint64(big); check(truncated.err(),"truncation");
}
void config() {
    Temp t; auto p=t.path/"test.ini"; Config c;
    check(!c.load(p),"first run");
    c.set(Config::kGlobalSection,"volume","80");c.set(Config::engineSection("retro"),"volume","60");
    c.set("test","engine","retro");c.set("test","fullscreen","yes");
    check(c.settingsFor("test").at("volume")=="60","inheritance");
    c.set("test","volume","40");check(!c.save(),"save config");
    Config d;check(!d.load(p) && d.settingsFor("test").at("volume")=="40","reload config");
    d.unset("test","volume");check(d.settingsFor("test").at("volume")=="60","unset override");
    check(d.get("test","missing","default")=="default","fallback");
}
void filesystem() {
    Temp t; std::filesystem::create_directory(t.path/"Data");
    auto p=t.path/"Data"/"Test.BIN";
    check(writeFile(p,{'a','b','c'}),"write file");
    std::vector<uint8_t> data;check(readFile(p,data) && data==std::vector<uint8_t>{'a','b','c'},"read file");
    auto found=fs::findFile(t.path,"data/test.bin");
    check(found.has_value() && std::filesystem::equivalent(*found,p),"case-insensitive file");
    check(!fs::findFile(t.path,"missing.bin"),"missing file");
    check(fs::md5File(p,0)==std::optional<std::string>("900150983cd24fb0d6963f7d28e17f72"),"MD5 abc");
    check(fs::normalizeDosPath("data\\Test.bin;1")=="DATA/TEST.BIN","path normalize");
}
void textTest() {
    check(text::equalsIgnoreCase("KeyCard","keycard"),"case");
    check(text::matchGlob("level01.GLb","level??.glb"),"glob");
    check(text::trim("  hello \t")=="hello","trim");
    uint16_t u[]={0xd83d,0xde00};auto utf=text::utf16leToUtf8(u,2);
    size_t i=0;check(text::nextUtf8(utf,i)==0x1f600 && i==utf.size(),"unicode");
}
void types() {
    check(!Error::success() && bool(Error::fail("failure")),"error semantics");
    Surface s;s.create(3,2,PixelFormat::kRGBA32);
    check(s.pitch==12 && s.pixels.size()==24 && s.row(1)==s.pixels.data()+12,"surface");
}
void logging() {
    int prev=log::debugLevel();log::setDebugLevel(2);check(log::debugLevel()==2,"debug level");log::setDebugLevel(prev);
}
}
int main(int argc,char **argv) {
    try {
        if(argc!=2) return 2;
        std::string_view t=argv[1];
        if(t=="bytes") bytes();else if(t=="streams") streams();else if(t=="serializer") serializer();
        else if(t=="config") config();else if(t=="filesystem") filesystem();else if(t=="text") textTest();
        else if(t=="types") types();else if(t=="logging") logging();else return 2;
        return 0;
    } catch(const std::exception &e) { std::cerr<<e.what()<<'\n';return 1; }
}
