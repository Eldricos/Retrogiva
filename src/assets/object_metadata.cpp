// SPDX-License-Identifier: GPL-3.0-or-later
#include "assets/gltf.h"
#include <array>
#include <map>
#include <set>
#include <charconv>
#include <cmath>
namespace retrogiva::assets {
namespace {
// Small bounded reader for extras only, not a replacement for cgltf.
// Decode JSON escapes for keys and ASCII metadata; unknown values skipped.
struct Json {
    std::string_view s;size_t p=0;
    void ws(){while(p<s.size()&&(s[p]==' '||s[p]=='\t'||s[p]=='\r'||s[p]=='\n'))++p;}
    bool take(char c){ws();if(p==s.size()||s[p]!=c)return false;++p;return true;}
    bool literal(std::string_view v){ws();if(s.substr(p,v.size())!=v)return false;p+=v.size();return true;}
    int hex(){if(p>=s.size())return -1;char c=s[p++];if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
    bool code(unsigned &n){n=0;for(int i=0;i<4;++i){int h=hex();if(h<0)return false;n=n*16+unsigned(h);}return true;}
    bool string(std::string &out){
        out.clear();if(!take('"'))return false;
        while(p<s.size()){
            unsigned char c=s[p++];if(c=='"')return true;if(c<32)return false;
            if(c!='\\'){out+=char(c);continue;}
            if(p==s.size())return false;
            switch(s[p++]){
            case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;
            case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
            case 'u':{unsigned n;if(!code(n))return false;
                if(n>=0xd800&&n<=0xdbff){unsigned lo;if(p+2>s.size()||s[p++]!='\\'||s[p++]!='u'||!code(lo)||lo<0xdc00||lo>0xdfff)return false;n=0x10000+(n-0xd800)*1024+lo-0xdc00;}
                else if(n>=0xdc00&&n<=0xdfff)return false;
                if(n<128)out+=char(n);
                else if(n<2048){out+=char(0xc0|(n>>6));out+=char(0x80|(n&63));}
                else if(n<65536){out+=char(0xe0|(n>>12));out+=char(0x80|((n>>6)&63));out+=char(0x80|(n&63));}
                else{out+=char(0xf0|(n>>18));out+=char(0x80|((n>>12)&63));out+=char(0x80|((n>>6)&63));out+=char(0x80|(n&63));}
                break;}
            default:return false;
            }
        }return false;
    }
    bool number(){
        ws();if(p<s.size()&&s[p]=='-')++p;
        auto digit=[&](){return p<s.size()&&s[p]>='0'&&s[p]<='9';};
        if(!digit())return false;if(s[p]=='0')++p;else while(digit())++p;
        if(p<s.size()&&s[p]=='.'){++p;if(!digit())return false;while(digit())++p;}
        if(p<s.size()&&(s[p]=='e'||s[p]=='E')){++p;if(p<s.size()&&(s[p]=='+'||s[p]=='-'))++p;if(!digit())return false;while(digit())++p;}
        return true;
    }
    bool skip(unsigned depth=0){
        if(depth>32)return false;ws();if(p==s.size())return false;
        std::string tmp;
        if(s[p]=='"')return string(tmp);
        if(take('{')){if(take('}'))return true;do{if(!string(tmp)||!take(':')||!skip(depth+1))return false;}while(take(','));return take('}');}
        if(take('[')){if(take(']'))return true;do{if(!skip(depth+1))return false;}while(take(','));return take(']');}
        return literal("true")||literal("false")||literal("null")||number();
    }
    bool done(){ws();return p==s.size();}
};
using K=ObjectKind;
constexpr std::array<std::pair<std::string_view,K>,15> kinds{{
    {"render",K::render},{"room",K::room},{"portal",K::portal},{"collision",K::collision},
    {"player_spawn",K::player_spawn},{"enemy_spawn",K::enemy_spawn},{"door",K::door},
    {"keycard_reader",K::keycard_reader},{"trigger",K::trigger},{"pickup",K::pickup},
    {"navigation",K::navigation},{"audio_emitter",K::audio_emitter},{"point_light",K::point_light},{"elevator",K::elevator},{"particle_emitter",K::particle_emitter}}};
bool identifier(std::string_view s){
    if(s.empty()||s.size()>128)return false;
    for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))return false;
    return true;
}
bool defaultVisible(K k){return k==K::render||k==K::elevator||k==K::door||k==K::keycard_reader||k==K::pickup;}
bool meshRequired(K k){return k==K::render||k==K::room||k==K::portal||k==K::collision||k==K::elevator||k==K::door||k==K::trigger||k==K::navigation;}
}
bool parseLightmapExtra(std::string_view json,int &slot){
    slot=-1;if(json.empty())return true;if(json.size()>16384)return false;
    Json j{json};if(!j.take('{'))return j.skip()&&j.done();
    bool seen=false;
    if(!j.take('}')){
        do{
            std::string key;if(!j.string(key)||!j.take(':'))return false;
            if(key!="rg_lightmap_texture"){if(!j.skip())return false;continue;}
            if(seen)return false;seen=true;j.ws();size_t begin=j.p;
            if(!j.number())return false;
            auto value=json.substr(begin,j.p-begin);
            if(value.empty()||value[0]<'0'||value[0]>'9')return false;
            auto [end,ec]=std::from_chars(value.data(),value.data()+value.size(),slot);
            if(ec!=std::errc{}||end!=value.data()+value.size()||slot<0)return false;
        }while(j.take(','));
        if(!j.take('}'))return false;
    }
    return j.done();
}
bool parseObjectMetadata(std::string_view json,ObjectMetadata &out,std::string &error){
    out={};error.clear();auto fail=[&](const char *m){error=m;return false;};
    if(json.empty())return true;
    if(json.size()>16384)return fail("Node extras exceed 16 KiB");
    Json j{json};j.ws();
    if(!j.take('{')){if(!j.skip()||!j.done())return fail("Invalid extras JSON");return true;}
    ObjectMetadata m;std::set<std::string> seen;std::string kind;
    bool visibleSet=false,lightSet=false,triggerSet=false;
    if(!j.take('}')){
        do{
            std::string key;if(!j.string(key)||!j.take(':'))return fail("Invalid extras property");
            if(!key.starts_with("rg_")){if(!j.skip())return fail("Invalid unrelated extra");continue;}
            if(!seen.insert(key).second)return fail("Duplicate Retrogiva property");
            if(key=="rg_version"){if(!j.literal("1"))return fail("Unsupported metadata version");m.version=1;}
            else if(key=="rg_visible"){
                visibleSet=true;
                if(j.literal("true")||j.literal("1"))m.visible=true;
                else if(j.literal("false")||j.literal("0"))m.visible=false;
                else return fail("rg_visible must be boolean or 0/1");
            }else if(key=="rg_trigger_mode"||key=="rg_trigger_action"){
                triggerSet=true;std::string value;
                if(!j.string(value))return fail("Invalid trigger property");
                if(key=="rg_trigger_mode"){
                    if(value=="enter")m.triggerMode=TriggerMode::enter;
                    else if(value=="exit")m.triggerMode=TriggerMode::exit;
                    else if(value=="hold")m.triggerMode=TriggerMode::hold;
                    else if(value=="once")m.triggerMode=TriggerMode::once;
                    else return fail("Unknown trigger mode");
                }else{
                    if(value=="open")m.triggerAction=TriggerAction::open;
                    else if(value=="close")m.triggerAction=TriggerAction::close;
                    else if(value=="toggle")m.triggerAction=TriggerAction::toggle;
                    else return fail("Unknown trigger action");
                }
            }else if(key.starts_with("rg_light_")){
                lightSet=true;auto &l=m.light;
                if(key=="rg_light_motion"){
                    std::string v;if(!j.string(v))return fail("Invalid light motion");
                    if(v=="steady")l.motion=LightMotion::steady;else if(v=="flicker")l.motion=LightMotion::flicker;
                    else if(v=="pulse")l.motion=LightMotion::pulse;else return fail("Unknown light motion");
                }else{
                    float *v=nullptr;
                    if(key=="rg_light_r")v=&l.color[0];else if(key=="rg_light_g")v=&l.color[1];else if(key=="rg_light_b")v=&l.color[2];
                    else if(key=="rg_light_radius")v=&l.radius;else if(key=="rg_light_intensity")v=&l.intensity;
                    else if(key=="rg_light_low")v=&l.low;else if(key=="rg_light_hz")v=&l.frequency;
                    else return fail("Unknown light property");
                    j.ws();size_t begin=j.p;if(!j.number())return fail("Invalid light number");
                    auto s=json.substr(begin,j.p-begin);auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),*v);
                    if(ec!=std::errc{}||end!=s.data()+s.size()||!std::isfinite(*v))return fail("Invalid light number");
                }
            }else{
                std::string *slot=nullptr;
                if(key=="rg_kind")slot=&kind;else if(key=="rg_id")slot=&m.id;else if(key=="rg_room")slot=&m.room;
                else if(key=="rg_room_to")slot=&m.roomTo;else if(key=="rg_target")slot=&m.target;
                else if(key=="rg_resource")slot=&m.resource;else if(key=="rg_key")slot=&m.key;
                else return fail("Unknown Retrogiva property");
                if(!j.string(*slot)||!identifier(*slot))return fail("Invalid Retrogiva identifier");
            }
        }while(j.take(','));
        if(!j.take('}'))return fail("Invalid extras object");
    }
    if(!j.done())return fail("Trailing extras data");
    if(seen.empty())return true;
    if(m.version!=1||m.id.empty()||kind.empty())return fail("Tagged object requires rg_version, rg_id and rg_kind");
    bool found=false;for(auto [name,k]:kinds)if(name==kind){m.kind=k;found=true;break;}
    if(!found)return fail("Unknown object kind");
    if(!visibleSet)m.visible=defaultVisible(m.kind);
    if(triggerSet&&(m.kind!=K::trigger||m.target.empty()))return fail("Trigger properties require trigger and target");
    if(m.kind==K::trigger&&m.triggerMode==TriggerMode::hold&&m.triggerAction==TriggerAction::toggle)return fail("Hold trigger requires open or close action");
    if(lightSet&&m.kind!=K::point_light)return fail("Light properties require point_light");
    if(m.kind==K::point_light){
        const auto &l=m.light;
        if(m.visible||!atmosphere::valid({{},l.color,l.radius,l.intensity})||l.radius<.01f||l.radius>1000||
           !std::isfinite(l.low)||l.low<0||l.low>1||!std::isfinite(l.frequency)||l.frequency<0||l.frequency>60)
            return fail("Invalid point light parameters or visibility");
    }
    if(m.kind==K::portal&&(m.room.empty()||m.roomTo.empty()||m.room==m.roomTo))return fail("Portal requires distinct rooms");
    if(m.kind!=K::portal&&!m.roomTo.empty())return fail("rg_room_to is portal-only");
    if(m.kind==K::keycard_reader&&(m.target.empty()||m.key.empty()))return fail("Reader requires target door and key");
    if(m.kind!=K::keycard_reader&&m.kind!=K::door&&!m.key.empty())return fail("rg_key is door/reader-only");
    if(m.kind==K::particle_emitter&&(m.visible||(m.resource!="steam"&&m.resource!="motes")))return fail("Invalid particle emitter preset or visibility");
    if((m.kind==K::enemy_spawn||m.kind==K::pickup||m.kind==K::audio_emitter)&&m.resource.empty())return fail("Object requires resource identifier");
    if(!m.resource.empty()&&m.kind!=K::enemy_spawn&&m.kind!=K::pickup&&m.kind!=K::audio_emitter&&m.kind!=K::particle_emitter)return fail("Unexpected resource identifier");
    if(!m.target.empty()&&m.kind!=K::keycard_reader&&m.kind!=K::trigger)return fail("Unexpected target reference");
    out=std::move(m);return true;
}
bool resolveObjectMetadata(StaticScene &s,std::string &error){
    error.clear();s.objects.clear();s.renderInstances.clear();
    std::map<std::string,size_t> ids;
    auto fail=[&](size_t k,const char *m){error="Node "+std::to_string(k)+": "+m;return false;};
    for(size_t k=0;k<s.nodes.size();++k){
        auto &n=s.nodes[k];auto &m=n.metadata;m.roomNode=m.roomToNode=m.targetNode=-1;
        if(!n.active)continue;
        if(m.version){
            if(!ids.emplace(m.id,k).second)return fail(k,"Duplicate active object ID");
            if(meshRequired(m.kind)&&n.mesh<0)return fail(k,"Object kind requires mesh geometry");
            if(m.kind==K::particle_emitter&&n.mesh>=0)return fail(k,"Particle emitter requires nonmesh helper");
            if(m.kind==K::point_light&&n.mesh>=0)return fail(k,"Point light requires nonmesh helper");
            s.objects.push_back(k);
        }
        if(n.mesh>=0&&m.visible)s.renderInstances.push_back(k);
    }
    for(size_t k:s.objects){
        auto &m=s.nodes[k].metadata;
        auto resolve=[&](const std::string &id,int &index,bool room,bool door){
            if(id.empty())return true;
            auto it=ids.find(id);if(it==ids.end())return false;
            auto kind=s.nodes[it->second].metadata.kind;
            if((room&&kind!=K::room)||(door&&kind!=K::door)||it->second==k)return false;
            index=int(it->second);return true;
        };
        if(!resolve(m.room,m.roomNode,true,false)||!resolve(m.roomTo,m.roomToNode,true,false)||
           !resolve(m.target,m.targetNode,false,m.kind==K::keycard_reader))return fail(k,"Missing, self or wrong-kind active object reference");
        if(m.kind==K::trigger&&!m.target.empty()){
            auto k=s.nodes[size_t(m.targetNode)].metadata.kind;
            if(k!=K::door&&k!=K::elevator)return fail(size_t(m.targetNode),"Trigger target must be door or elevator");
        }
        if(m.kind==K::keycard_reader){
            const auto &door=s.nodes[size_t(m.targetNode)].metadata;
            if(!door.key.empty()&&door.key!=m.key)return fail(k,"Reader key conflicts with door key");
        }
    }
    return true;
}
}
