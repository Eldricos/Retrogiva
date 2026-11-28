// SPDX-License-Identifier: GPL-3.0-or-later
#include "common/archive.h"
#include "common/zip.h"
#include "common/inflate.h"
#include "common/stream.h"
#include "common/bytes.h"
#include "image/image.h"
#include "image/bmp.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace reluva;
namespace {
void check(bool ok,const char *msg){if(!ok) throw std::runtime_error(msg);}
struct Temp {
    std::filesystem::path path;
    Temp(){
        auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
        for(int i=0;i<100;++i){
            path=std::filesystem::temp_directory_path()/("retrogiva-res-"+std::to_string(stamp)+"-"+std::to_string(i));
            if(std::filesystem::create_directory(path))return;
        }
        throw std::runtime_error("cannot create temporary directory");
    }
    ~Temp(){std::error_code ec;std::filesystem::remove_all(path,ec);}
};
std::unique_ptr<DirectoryArchive> directoryAt(const std::filesystem::path &p){
    auto a=std::make_unique<DirectoryArchive>();check(!a->open(p),"open directory");return a;
}
void directory(){
    Temp t;std::filesystem::create_directory(t.path/"Textures");
    check(writeFile(t.path/"Textures"/"Brass.TGA",{1,2,3}),"write");
    auto a=directoryAt(t.path);std::vector<uint8_t> out;
    check(a->has("textures\\brass.tga") && !a->read("TEXTURES/brass.tga",out) && out==std::vector<uint8_t>{1,2,3},"case and separators");
    check(a->list().size()==1 && bool(a->read("missing",out)),"listing/missing");
    DirectoryArchive shallow;check(!shallow.open(t.path,0) && shallow.list().empty(),"depth");
}
void priority(){
    Temp t;auto a=t.path/"a",b=t.path/"b",c=t.path/"c";
    for(const auto &p:{a,b,c})std::filesystem::create_directory(p);
    check(writeFile(a/"key",{1}) && writeFile(b/"KEY",{2}) && writeFile(c/"key",{3}) && writeFile(a/"other",{9}),"fixtures");
    SearchSet s;s.add(directoryAt(a),0);s.add(directoryAt(b),10);s.add(directoryAt(c),10);
    std::vector<uint8_t> out;
    check(!s.read("key",out) && out==std::vector<uint8_t>{3},"newest equal priority");
    check(!s.read("other",out) && out==std::vector<uint8_t>{9} && s.list().size()==2,"fallback and dedup");
    s.clear();check(!s.has("key"),"clear");
}
// Single-entry ZIP with an independently known CRC for ASCII abc.
std::vector<uint8_t> zipFixture(uint16_t method,bool badCrc=false){
    MemoryWriteStream w;
    const std::string name="Data/Test.txt";
    const std::vector<uint8_t> raw=method==8?std::vector<uint8_t>{0x4b,0x4c,0x4a,0x06,0x00}:std::vector<uint8_t>{'a','b','c'};
    const uint32_t crc=badCrc?0:0x352441c2;
    auto u16=[&](uint16_t v){w.writeUint16LE(v);};
    auto u32=[&](uint32_t v){w.writeUint32LE(v);};
    u32(0x04034b50);u16(20);u16(0);u16(method);u16(0);u16(0);
    u32(crc);u32(uint32_t(raw.size()));u32(3);u16(uint16_t(name.size()));u16(0);
    w.writeString(name);w.write(raw.data(),uint32_t(raw.size()));
    uint32_t central=w.size();
    u32(0x02014b50);u16(20);u16(20);u16(0);u16(method);u16(0);u16(0);
    u32(crc);u32(uint32_t(raw.size()));u32(3);u16(uint16_t(name.size()));u16(0);u16(0);u16(0);u16(0);u32(0);u32(0);
    w.writeString(name);
    uint32_t size=w.size()-central;
    u32(0x06054b50);u16(0);u16(0);u16(1);u16(1);u32(size);u32(central);u16(0);
    return w.data();
}
void zip(){
    Temp t;auto p=t.path/"data.pak";std::vector<uint8_t> out;
    for(uint16_t method:{uint16_t(0),uint16_t(8)}){
        check(writeFile(p,zipFixture(method)),"write zip");ZipArchive z;
        check(!z.open(p) && z.entries().size()==1 && z.entries()[0].method==method,"open zip");
        check(!z.read("data/test.txt",out) && out==std::vector<uint8_t>{'a','b','c'},"zip decode");
        check(bool(z.read("missing",out)),"missing zip entry");
        check(writeFile(p,zipFixture(method,true)),"write corrupt zip");
        check(!z.open(p) && bool(z.read("data/test.txt",out)),"CRC rejection");
    }
    auto truncated=zipFixture(0);truncated.resize(20);
    check(writeFile(p,truncated),"write truncated");ZipArchive z;check(bool(z.open(p)),"truncated zip");
}
void compression(){
    const std::vector<uint8_t> raw{0x4b,0x4c,0x4a,0x06,0x00};
    const std::vector<uint8_t> expected{'a','b','c'};
    std::vector<uint8_t> out;
    check(crc32(expected.data(),expected.size())==0x352441c2,"CRC vector");
    check(!inflateRaw(raw.data(),raw.size(),3,out) && out==expected,"raw deflate");
    check(bool(inflateRaw(raw.data(),raw.size(),4,out)),"incorrect size");
    size_t consumed=0;check(!inflateStream(raw.data(),raw.size(),out,consumed,3) && out==expected && consumed==raw.size(),"stream inflate");
    check(bool(inflateStream(raw.data(),raw.size(),out,consumed,2)),"stream output limit");
    std::vector<uint8_t> zlib{0x78,0x9c,0x4b,0x4c,0x4a,0x06,0x00,0x02,0x4d,0x01,0x27};
    check(!inflateZlib(zlib.data(),zlib.size(),3,out) && out==expected,"zlib");
    zlib.back()^=1;check(bool(inflateZlib(zlib.data(),zlib.size(),3,out)),"Adler rejection");
}
void images(){
    image::Image src;src.w=2;src.h=2;src.rgba={255,0,0,255,0,255,0,128,0,0,255,255,255,255,255,0};
    image::Image dst;
    check(!image::decode(image::encodePng(src),dst) && dst.w==2 && dst.h==2 && dst.rgba==src.rgba,"PNG RGBA round trip");
    check(!image::decode(image::encodeTga(src,true),dst) && dst.rgba==src.rgba,"TGA RGBA round trip");
    check(bool(image::decode({1,2,3},dst)) && dst.rgba.empty(),"invalid image");
    Surface surface;surface.create(2,2,PixelFormat::kRGBA32);
    image::blit(surface,src,0,0);check(surface.pixels[0]==255 && surface.pixels[3]==255,"opaque blit");
}
void bitmap(){
    // 1x1 24-bit BMP: BGR=(30,20,10), row padded to four bytes.
    std::vector<uint8_t> b(58,0);
    b[0]='B';b[1]='M';writeLE32(b.data()+2,58);writeLE32(b.data()+10,54);
    writeLE32(b.data()+14,40);writeLE32(b.data()+18,1);writeLE32(b.data()+22,1);
    writeLE16(b.data()+26,1);writeLE16(b.data()+28,24);writeLE32(b.data()+34,4);
    b[54]=30;b[55]=20;b[56]=10;
    image::Bitmap bmp;check(!image::decodeBmp(b,bmp) && !bmp.indexed() && bmp.surface.w==1 && bmp.surface.h==1,"BMP dimensions");
    check(bmp.surface.pixels==std::vector<uint8_t>{10,20,30,255},"BMP channels");
    image::Image img;check(!image::decode(b,img) && img.rgba==bmp.surface.pixels,"generic BMP");
    b.resize(20);check(bool(image::decodeBmp(b,bmp)),"truncated BMP");
}
}
int main(int argc,char **argv){
    try{
        if(argc!=2)return 2;std::string_view t=argv[1];
        if(t=="directory")directory();else if(t=="priority")priority();else if(t=="zip")zip();
        else if(t=="compression")compression();else if(t=="images")images();else if(t=="bitmap")bitmap();else return 2;
        return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
