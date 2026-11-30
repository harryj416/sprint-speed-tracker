#include "../gnss_protocol.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
 gnss::Rate r;assert(r.observe(1000,1,86400000));assert(!r.observe(1000,10,86400000));assert(r.sequence==1);for(int i=1;i<=40;i++)r.observe(1000+i*100,1+i*100,86400000);assert(std::abs(r.hz()-10)<1e-6);assert(r.delta==100);assert(!r.fresh(6000));
 gnss::Rate wrap;wrap.observe(86399900,0,86400000);wrap.observe(0,100,86400000);assert(wrap.delta==100);assert(wrap.hz()==10);
 gnss::Rate slow;for(int i=0;i<8;i++)slow.observe(i*1000,i*1000,86400000);assert(slow.hz()==1);slow.observe(100,8000,86400000);assert(slow.count==0);
 uint32_t ms;assert(gnss::utcMillis("235959.90",ms)&&ms==86399900);assert(!gnss::utcMillis("",ms));assert(!gnss::utcMillis("246001",ms));
 gnss::Decoder d;int textCount=0,binaryCount=0;
 auto text=[&](const std::string&s){textCount++;assert(s=="$TEST*00");};auto binary=[&](uint8_t c,uint8_t id,const uint8_t*p,size_t n){binaryCount++;assert(c==1&&id==7&&n==92);gnss::Pvt v;assert(v.decode(p,n));assert(v.valid&&v.speed==5000&&v.sAcc==100&&v.east==-1000);};
 std::vector<uint8_t> payload(92,0);payload[20]=3;payload[21]=1;payload[60]=0x88;payload[61]=0x13;payload[68]=100;uint32_t neg=uint32_t(-1000);for(int i=0;i<4;i++)payload[52+i]=(neg>>(i*8))&255;
 auto frame=gnss::packet(1,7,payload);for(auto c:frame)d.feed(c,1,text,binary);assert(binaryCount==1);
 frame.back()^=1;for(auto c:frame)d.feed(c,2,text,binary);assert(binaryCount==1&&d.bad==1);
 for(char c:std::string("$TEST*00\r\n"))d.feed(c,3,text,binary);assert(textCount==1);
 d.feed(0xb5,4,text,binary);d.feed(0x62,4,text,binary);for(char c:std::string("$TEST*00\n"))d.feed(c,1000,text,binary);assert(textCount==2);
 auto cfg=gnss::fastConfig();bool configChecked=false;gnss::Decoder check;for(auto c:cfg)check.feed(c,1,[](auto){assert(false);},[&](uint8_t c,uint8_t id,const uint8_t*p,size_t n){assert(c==6&&id==0x8a);assert(n==26);assert(p[0]==0&&p[1]==1);assert(gnss::u32(p+4)==0x30210001&&p[8]==100&&p[9]==0);assert(gnss::u32(p+10)==0x30210002&&p[14]==1);configChecked=true;});assert(configChecked);
 payload[21]=0;gnss::Pvt invalid;assert(invalid.decode(payload.data(),92)&&!invalid.valid);assert(!invalid.decode(payload.data(),91));
 std::cout<<"PASS: 1/10 Hz, duplicate epochs, stale data, rollover, reset, UTC parsing, UBX checksum/demux/recovery, signed velocities, fix validity, RAM-only configuration.\n";
}
