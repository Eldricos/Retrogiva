// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/save.h"
#include <cmath>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <locale>
#include <set>
#include <sstream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
namespace retrogiva::game::save {
namespace {
bool id(const std::string& s){if(s.empty()||s.size()>256)return false;for(unsigned char c:s)if(c<32||c==127)return false;return true;}
bool actor(const Actor& a){if(!id(a.id)||a.hp<0||a.hp>maxHealthPoints)return false;for(float x:a.feet)if(!std::isfinite(x)||std::abs(x)>1000000)return false;return true;}
bool time(double x){return std::isfinite(x)&&x>=0&&x<=60;}
bool structural(const Snapshot& s){
    if(!id(s.scene)||!actor(s.player)||!std::isfinite(s.yaw)||!std::isfinite(s.pitch)||std::abs(s.yaw)>1000000||std::abs(s.pitch)>1.571f)return false;
    const auto& w=s.weapon;
    if(w.loaded<0||w.loaded>1000000||w.reserve<0||w.reserve>1000000||!time(w.cooldownLeft)||!time(w.reloadLeft)||w.sequence==std::numeric_limits<uint64_t>::max())return false;
    if(s.enemies.size()>maxRecords||s.mechanisms.size()>maxRecords||s.triggers.size()>maxRecords||s.pickups.size()>maxRecords||s.keys.size()>64)return false;
    std::set<std::string> entities{s.player.id},keys;
    for(const auto& a:s.enemies)if(!actor(a)||!entities.insert(a.id).second)return false;
    for(const auto& m:s.mechanisms)if(!id(m.id)||!entities.insert(m.id).second||!std::isfinite(m.fraction)||m.fraction<0||m.fraction>1||(m.locked&&(m.requested||m.fraction!=0)))return false;
    for(const auto& t:s.triggers)if(!id(t.id)||!entities.insert(t.id).second)return false;
    for(const auto& p:s.pickups)if(!id(p)||!entities.insert(p).second)return false;
    for(const auto& k:s.keys)if(!id(k)||!keys.insert(k).second)return false;
    return true;
}
void putActor(std::ostream& o,const Actor& a){o<<std::quoted(a.id)<<' '<<a.feet[0]<<' '<<a.feet[1]<<' '<<a.feet[2]<<' '<<a.hp<<'\n';}
bool getActor(std::istream& i,Actor& a){return bool(i>>std::quoted(a.id)>>a.feet[0]>>a.feet[1]>>a.feet[2]>>a.hp);}
bool tag(std::istream& i,const char* expected){std::string t;return bool(i>>t)&&t==expected;}
bool count(std::istream& i,const char* name,size_t& n){return tag(i,name)&&bool(i>>n)&&n<=maxRecords;}
bool fail(std::string& e,const char* msg){e=msg;return false;}
}
bool encode(const Snapshot& s,std::string& out,std::string& error){
    if(!structural(s))return fail(error,"Invalid save snapshot");
    std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(std::numeric_limits<double>::max_digits10);
    o<<"RETROGIVA_SAVE 1\nSCENE "<<std::quoted(s.scene)<<"\nPLAYER ";putActor(o,s.player);
    o<<"VIEW "<<s.yaw<<' '<<s.pitch<<' '<<s.thirdPerson<<' '<<s.complete<<"\nWEAPON "<<s.weapon.loaded<<' '<<s.weapon.reserve<<' '<<s.weapon.cooldownLeft<<' '<<s.weapon.reloadLeft<<' '<<s.weapon.sequence<<'\n';
    o<<"ENEMIES "<<s.enemies.size()<<'\n';for(const auto& a:s.enemies)putActor(o,a);
    o<<"MECHANISMS "<<s.mechanisms.size()<<'\n';for(const auto& m:s.mechanisms)o<<std::quoted(m.id)<<' '<<m.fraction<<' '<<m.requested<<' '<<m.locked<<'\n';
    o<<"TRIGGERS "<<s.triggers.size()<<'\n';for(const auto& t:s.triggers)o<<std::quoted(t.id)<<' '<<t.inside<<' '<<t.fired<<'\n';
    o<<"PICKUPS "<<s.pickups.size()<<'\n';for(const auto& p:s.pickups)o<<std::quoted(p)<<'\n';
    o<<"KEYS "<<s.keys.size()<<'\n';for(const auto& k:s.keys)o<<std::quoted(k)<<'\n';
    o<<"END\n";auto bytes=o.str();if(bytes.size()>maxBytes)return fail(error,"Save too large");
    out=std::move(bytes);error.clear();return true;
}
bool decode(std::string_view bytes,std::string_view scene,Snapshot& out,std::string& error){
    if(bytes.empty()||bytes.size()>maxBytes)return fail(error,"Invalid save size");
    std::istringstream i{std::string(bytes)};i.imbue(std::locale::classic());
    Snapshot s;int version=0;size_t n=0;
    if(!tag(i,"RETROGIVA_SAVE")||!(i>>version)||version!=1)return fail(error,"Unsupported save version");
    if(!tag(i,"SCENE")||!(i>>std::quoted(s.scene))||s.scene!=scene)return fail(error,"Incompatible scene");
    if(!tag(i,"PLAYER")||!getActor(i,s.player)||!tag(i,"VIEW")||!(i>>s.yaw>>s.pitch>>s.thirdPerson>>s.complete)||
       !tag(i,"WEAPON")||!(i>>s.weapon.loaded>>s.weapon.reserve>>s.weapon.cooldownLeft>>s.weapon.reloadLeft>>s.weapon.sequence))return fail(error,"Invalid player state");
    if(!count(i,"ENEMIES",n))return fail(error,"Invalid enemy count");
    s.enemies.resize(n);for(auto& a:s.enemies)if(!getActor(i,a))return fail(error,"Invalid enemy record");
    if(!count(i,"MECHANISMS",n))return fail(error,"Invalid mechanism count");
    s.mechanisms.resize(n);for(auto& m:s.mechanisms)if(!(i>>std::quoted(m.id)>>m.fraction>>m.requested>>m.locked))return fail(error,"Invalid mechanism record");
    if(!count(i,"TRIGGERS",n))return fail(error,"Invalid trigger count");
    s.triggers.resize(n);for(auto& t:s.triggers)if(!(i>>std::quoted(t.id)>>t.inside>>t.fired))return fail(error,"Invalid trigger record");
    if(!count(i,"PICKUPS",n))return fail(error,"Invalid pickup count");
    s.pickups.resize(n);for(auto& p:s.pickups)if(!(i>>std::quoted(p)))return fail(error,"Invalid pickup record");
    if(!count(i,"KEYS",n)||n>64)return fail(error,"Invalid key count");
    s.keys.resize(n);for(auto& k:s.keys)if(!(i>>std::quoted(k)))return fail(error,"Invalid key record");
    if(!tag(i,"END"))return fail(error,"Incomplete save");
    i>>std::ws;if(!i.eof()||!structural(s))return fail(error,"Invalid save data");
    out=std::move(s);error.clear();return true;
}
bool write(const std::filesystem::path& path,const Snapshot& s,std::string& error){
    std::string bytes;if(!encode(s,bytes,error))return false;
    auto tmp=path;tmp+=".tmp";
    std::error_code ec;
    // A single process owns this slot. Never overwrite an existing temp file
    // (including a stale temp or symlink); caller can inspect/remove it.
    auto status=std::filesystem::symlink_status(tmp,ec);
    if(status.type()!=std::filesystem::file_type::not_found)return fail(error,"Save temporary file already exists or cannot be inspected");
    {std::ofstream o(tmp,std::ios::binary|std::ios::trunc);if(!o)return fail(error,"Cannot open temporary save");
    o.write(bytes.data(),std::streamsize(bytes.size()));o.close();if(!o){std::filesystem::remove(tmp,ec);return fail(error,"Cannot write save");}}
#ifdef _WIN32
    if(!MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){std::filesystem::remove(tmp,ec);return fail(error,"Cannot replace save");}
#else
    std::filesystem::rename(tmp,path,ec);if(ec){std::filesystem::remove(tmp,ec);return fail(error,"Cannot replace save");}
#endif
    error.clear();return true;
}
bool read(const std::filesystem::path& path,std::string_view scene,Snapshot& out,std::string& error){
    std::error_code ec;
    if(!std::filesystem::is_regular_file(path,ec)||ec)return fail(error,"Save is not a regular file");
    std::ifstream i(path,std::ios::binary);if(!i)return fail(error,"Cannot open save");
    std::string bytes(maxBytes+1,'\0');i.read(bytes.data(),std::streamsize(bytes.size()));auto n=i.gcount();
    if(i.bad()||(!i.eof()&&i.fail())||n>std::streamsize(maxBytes))return fail(error,"Cannot read save or size exceeded");
    bytes.resize(size_t(n));return decode(bytes,scene,out,error);
}
bool fingerprint(const std::filesystem::path& path,std::string& out,std::string& error){
    std::ifstream i(path,std::ios::binary);if(!i)return fail(error,"Cannot fingerprint scene");
    uint64_t hash=14695981039346656037ull,size=0;char buf[16384];
    while(i){i.read(buf,sizeof buf);auto n=i.gcount();size+=uint64_t(n);if(size>64ull*1024*1024)return fail(error,"Scene size exceeded");
        for(std::streamsize k=0;k<n;++k){hash^=static_cast<unsigned char>(buf[k]);hash*=1099511628211ull;}}
    if(i.bad()||!i.eof()||!size)return fail(error,"Cannot read scene fingerprint");
    std::ostringstream o;o.imbue(std::locale::classic());o<<"glb-fnv1a64-"<<std::hex<<std::setw(16)<<std::setfill('0')<<hash<<"-"<<size;
    out=o.str();error.clear();return true;
}
bool validate(std::string& error){
    Snapshot a;a.scene="test-scene";a.player={"spawn",{1,2,3},70};a.yaw=.4f;a.pitch=-.2f;a.thirdPerson=false;a.weapon={2,19,.12,.6,7};
    a.enemies.push_back({"enemy",{0,0,-3},0});a.mechanisms.push_back({"gate",.6,true,false});a.triggers.push_back({"plate",false,true});a.pickups={"card"};a.keys={"red"};
    std::string bytes,again;if(!encode(a,bytes,error))return false;
    Snapshot b;if(!decode(bytes,a.scene,b,error)||!encode(b,again,error)||again!=bytes)return fail(error,"Round trip");
    auto unchanged=[&](std::string_view bad,std::string_view scene){std::string check;return !decode(bad,scene,b,error)&&encode(b,check,error)&&check==bytes;};
    if(!unchanged(bytes,"wrong")||!unchanged(bytes.substr(0,bytes.size()-5),a.scene)||!unchanged(bytes+"junk",a.scene)||!unchanged(std::string(maxBytes+1,'x'),a.scene))return fail(error,"Invalid save acceptance");
    auto bad=bytes;bad.replace(bad.find("SAVE 1"),6,"SAVE 2");if(!unchanged(bad,a.scene))return fail(error,"Version acceptance");
    a.enemies.push_back(a.enemies.front());if(encode(a,again,error))return fail(error,"Duplicate ID acceptance");
    error.clear();return true;
}

// Filesystem tests use real OS replacement semantics, not mocked streams.
bool validateFilesystem(std::string& error){
    namespace fs=std::filesystem;
    std::error_code ec;auto root=fs::temp_directory_path(ec);
    if(ec)return fail(error,"Cannot locate test temporary directory");
    auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path dir;
    for(unsigned i=0;i<100;++i){
        auto candidate=root/("retrogiva-save-test-"+std::to_string(stamp)+"-"+std::to_string(i));
        ec.clear();if(fs::create_directory(candidate,ec)){dir=candidate;break;}
        if(ec&&ec!=std::errc::file_exists)return fail(error,"Cannot create test directory");
    }
    if(dir.empty())return fail(error,"Cannot reserve test directory");
    struct Cleanup{fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}} cleanup{dir};
    const auto path=dir/"slot.rgs",tmp=dir/"slot.rgs.tmp";
    Snapshot a;a.scene="filesystem-test";a.player={"spawn",{1,0,2},70};a.weapon={5,24,.1,0,1};
    Snapshot b=a;b.player.hp=40;b.weapon={4,24,.2,0,2};
    std::string aa,bb,actual;if(!encode(a,aa,error)||!encode(b,bb,error))return false;
    auto raw=[&](const fs::path& p,const std::string& data){std::ofstream out(p,std::ios::binary|std::ios::trunc);out.write(data.data(),std::streamsize(data.size()));out.close();return bool(out);};
    auto same=[&](const fs::path& p,const std::string& expected){
        std::ifstream in(p,std::ios::binary);if(!in)return false;
        std::string bytes((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());return !in.bad()&&bytes==expected;
    };
    Snapshot loaded=a;
    auto rejected=[&](const fs::path& p,std::string_view scene){
        return !read(p,scene,loaded,error)&&encode(loaded,actual,error)&&actual==aa;
    };
    if(!rejected(path,a.scene)||!rejected(dir,a.scene))return fail(error,"Missing or directory save accepted");
    if(!write(path,a,error)||!same(path,aa)||fs::exists(tmp,ec))return fail(error,"Initial save");
    if(!write(path,b,error)||!same(path,bb)||fs::exists(tmp,ec))return fail(error,"Replacement save");
    if(!read(path,b.scene,loaded,error)||!encode(loaded,actual,error)||actual!=bb)return fail(error,"Filesystem round trip");
    loaded=a;
    if(!rejected(path,"other-scene"))return fail(error,"Wrong scene changed output");
    auto invalid=b;invalid.player.hp=-1;
    if(write(path,invalid,error)||!same(path,bb))return fail(error,"Invalid write changed slot");
    if(!raw(tmp,"stale")||write(path,a,error)||!same(path,bb)||!same(tmp,"stale"))return fail(error,"Stale temporary file protection");
    if(!fs::remove(tmp,ec)||ec)return fail(error,"Remove test temp");
    if(!fs::create_directory(tmp,ec)||ec||write(path,a,error)||!same(path,bb)||!fs::is_directory(tmp,ec))return fail(error,"Temporary directory protection");
    if(!fs::remove(tmp,ec)||ec)return fail(error,"Remove test temp directory");
    const auto blocked=dir/"blocked.rgs";auto blockedTmp=blocked;blockedTmp+=".tmp";
    if(!fs::create_directory(blocked,ec)||ec||write(blocked,a,error)||!fs::is_directory(blocked,ec)||fs::exists(blockedTmp,ec))return fail(error,"Replacement failure cleanup");
    if(write(dir/"missing-parent"/"slot.rgs",a,error)||!same(path,bb))return fail(error,"Missing parent write");
    const auto malformed=dir/"invalid.rgs";
    if(!raw(malformed,aa.substr(0,aa.size()-5))||!rejected(malformed,a.scene)||
       !raw(malformed,std::string(maxBytes+1,'x'))||!rejected(malformed,a.scene))return fail(error,"Malformed or oversized file");
    const auto asset=dir/"scene.glb",renamed=dir/"renamed.glb";std::string first,second,changed;
    if(!raw(asset,"original bytes")||!fingerprint(asset,first,error))return fail(error,"Fingerprint initial");
    fs::rename(asset,renamed,ec);
    if(ec||!fingerprint(renamed,second,error)||first!=second||!raw(renamed,"changed! bytes")||
       !fingerprint(renamed,changed,error)||first==changed)return fail(error,"Fingerprint compatibility");
    fs::remove_all(dir,ec);if(ec)return fail(error,"Test cleanup");
    error.clear();return true;
}
}
