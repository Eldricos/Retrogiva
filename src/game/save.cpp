// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/save.h"
#include <cmath>
#include <fstream>
#include <iomanip>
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
    std::ifstream i(path,std::ios::binary);if(!i)return fail(error,"Cannot open save");
    std::string bytes(maxBytes+1,'\0');i.read(bytes.data(),std::streamsize(bytes.size()));auto n=i.gcount();
    if(i.bad()||n>std::streamsize(maxBytes))return fail(error,"Cannot read save or size exceeded");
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
}
