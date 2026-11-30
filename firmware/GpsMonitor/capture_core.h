#pragma once
#include <stdint.h>
#include <stddef.h>
#include <cstring>
namespace capture {
struct ImuRow {uint64_t us;uint32_t sequence;uint8_t bytes[7];};
struct GpsRow {uint64_t us;uint8_t pvt[92];uint32_t backlog;};
struct ClockRow {uint64_t before,after;uint32_t ticks;};
struct Event {uint64_t us;uint32_t code,value;};
static_assert(sizeof(ImuRow)==24,"IMU record layout");
struct Core {
 ImuRow* imu=nullptr;GpsRow* gps=nullptr;ClockRow* clocks=nullptr;
 size_t imuCapacity=0,gpsCapacity=0,clockCapacity=0,imuCount=0,gpsCount=0,clockCount=0;
 Event events[128];size_t eventCount=0;uint32_t id=0,accelCount=0,gyroCount=0,timestampCount=0,overruns=0,clips=0,unknownTags=0,lostEvents=0;
 bool active=false,hasData=false,bench=false;uint64_t start=0,end=0;
 const char* reason="Ready";
 bool available()const{return imu&&gps&&clocks&&imuCapacity&&gpsCapacity&&clockCapacity;}
 bool begin(uint64_t now,bool replace,bool indoors=false){
  if(active||!available()||(hasData&&!replace))return false;
  imuCount=gpsCount=clockCount=eventCount=0;accelCount=gyroCount=timestampCount=overruns=clips=unknownTags=lostEvents=0;
  start=end=now;bench=indoors;hasData=active=true;id++;reason="Recording";event(now,1,0);return true;
 }
 void event(uint64_t now,uint32_t code,uint32_t value=0){if(!active)return;if(eventCount<128)events[eventCount++]={now,code,value};else lostEvents++;}
 void stop(uint64_t now,const char* why="Stopped"){if(active){event(now,2,0);active=false;end=now;reason=why;}}
 void tick(uint64_t now){if(active&&now-start>=180000000ULL)stop(now,"Three-minute limit reached");}
 void fifo(uint64_t now,const uint8_t* b){
  if(!active)return;if(imuCount>=imuCapacity){stop(now,"IMU memory full");return;}
  auto& r=imu[imuCount];r.us=now;r.sequence=imuCount;std::memcpy(r.bytes,b,7);imuCount++;
  unsigned tag=b[0]>>3;
  if(tag==1)gyroCount++;else if(tag==2)accelCount++;else if(tag==4)timestampCount++;else if(tag!=5)unknownTags++;
  if(tag==1||tag==2){for(unsigned i=1;i<7;i+=2){int16_t v=int16_t(uint16_t(b[i])|uint16_t(b[i+1])<<8);if(v>=32700||v<=-32700){clips++;event(now,92,tag);break;}}}
 }
 void gnss(uint64_t now,const uint8_t* b,uint32_t backlog=0){if(!active)return;if(gpsCount>=gpsCapacity){stop(now,"GNSS memory full");return;}auto& r=gps[gpsCount++];r.us=now;r.backlog=backlog;std::memcpy(r.pvt,b,92);}
 void clock(uint64_t before,uint64_t after,uint32_t ticks){if(!active)return;if(clockCount>=clockCapacity){stop(after,"Clock memory full");return;}clocks[clockCount++]={before,after,ticks};}
 void overrun(uint64_t now,uint32_t flags){if(active){overruns++;event(now,90,flags);}}
};
}
