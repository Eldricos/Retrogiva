// SPDX-License-Identifier: GPL-3.0-or-later
#include "common/net.h"
#include "common/headless_system.h"
#include <iostream>
#include <stdexcept>
#include <string_view>
using namespace reluva;
namespace {
void check(bool ok,const char *msg){if(!ok)throw std::runtime_error(msg);}
void addresses(){
    net::Address a;check(net::parseAddress("127.0.0.1:1234",80,a)&&a.isLoopback()&&a.isLan()&&a.port==1234,"loopback");
    check(a.toString()=="127.0.0.1:1234","format");
    check(net::parseAddress("192.168.1.2",42,a)&&a.isLan()&&a.port==42,"private address");
    check(!net::parseAddress("256.1.2.3",80,a),"invalid address");
}
void loopback(){
    auto n=net::LoopbackNetwork::create();auto a=n->open(1234),b=n->open(1235);
    check(a&&b&&!n->open(1234),"port ownership");
    check(a->send({0x7f000001u,1235},{1,2,3}),"send");
    net::Address from;std::vector<uint8_t> bytes;
    check(b->receive(from,bytes)&&from.port==1234&&bytes==std::vector<uint8_t>{1,2,3},"receive");
    check(!b->receive(from,bytes),"drained");
    b.reset();check(bool(n->open(1235)),"reopen");
}
void headless(){
    HeadlessSystem sys;gfx::Renderer3D *r=nullptr;
    check(bool(sys.init3D(640,480,r))&&!r,"no GPU");
    check(!sys.initGraphics(640,480,PixelFormat::kRGBA32),"init");
    Surface s;s.create(640,480,PixelFormat::kRGBA32);sys.updateScreen(s);
    sys.setWindowTitle("fixture");sys.delayMillis(16);
    Event e;check(sys.frames()==1&&sys.title()=="fixture"&&sys.getMillis()==16&&!sys.pollEvent(e),"headless lifecycle");
}
}
int main(int argc,char **argv){
    try{if(argc!=2)return 2;std::string_view t=argv[1];
        if(t=="addresses")addresses();else if(t=="loopback")loopback();else if(t=="headless")headless();else return 2;
        return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
