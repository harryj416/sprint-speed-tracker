#pragma once
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "capture_core.h"
#include "gnss_protocol.h"
namespace capture {
struct Recorder: Core {
 char notes[121]={};uint8_t freqFine=0;String repKind="free";double targetMetres=10,targetLow=6,targetHigh=7;
 void allocate(){
  imuCapacity=4*1024*1024/sizeof(ImuRow);gpsCapacity=2000;clockCapacity=2000;
  imu=(ImuRow*)heap_caps_malloc(imuCapacity*sizeof(ImuRow),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  gps=(GpsRow*)heap_caps_malloc(gpsCapacity*sizeof(GpsRow),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  clocks=(ClockRow*)heap_caps_malloc(clockCapacity*sizeof(ClockRow),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 }
 void setNotes(const String& n){size_t k=0;for(size_t i=0;i<n.length()&&k<120;i++){char c=n[i];if(c>=32&&c<=126&&c!='"'&&c!='\\')notes[k++]=c;}notes[k]=0;}
 String json(){
  uint64_t now=esp_timer_get_time(),elapsed=hasData?((active?now:end)-start):0;
  return String("{\"repKind\":\"")+repKind+"\",\"targetMetres\":"+String(targetMetres,3)+",\"targetLow\":"+String(targetLow,3)+",\"targetHigh\":"+String(targetHigh,3)+",\"available\":"+(available()?"true":"false")+",\"active\":"+(active?"true":"false")+",\"hasData\":"+(hasData?"true":"false")+",\"id\":"+String(id)+",\"elapsedMs\":"+String((uint32_t)(elapsed/1000))+",\"accelSamples\":"+String(accelCount)+",\"gyroSamples\":"+String(gyroCount)+",\"timestampSamples\":"+String(timestampCount)+",\"gnssSamples\":"+String((unsigned)gpsCount)+",\"clockChecks\":"+String((unsigned)clockCount)+",\"fifoOverruns\":"+String(overruns)+",\"clips\":"+String(clips)+",\"unknownTags\":"+String(unknownTags)+",\"lostMarkers\":"+String(lostEvents)+",\"markerCount\":"+String((unsigned)eventCount)+",\"bench\":"+(bench?"true":"false")+",\"reason\":\""+reason+"\",\"notes\":\""+notes+"\"}";
 }
 template<class Sink> void binary(Sink emit,const String& boot){
  String meta="{\"format\":1,\"bootId\":\""+boot+"\",\"startHostUs\":"+String((unsigned long long)start)+",\"endHostUs\":"+String((unsigned long long)end)+",\"imuCount\":"+String((unsigned)imuCount)+",\"gpsCount\":"+String((unsigned)gpsCount)+",\"clockCount\":"+String((unsigned)clockCount)+",\"eventCount\":"+String((unsigned)eventCount)+",\"freqFine\":"+String(freqFine)+",\"capture\":"+json()+"}";
  char chunk[4096];size_t used=0;
  auto byte=[&](uint8_t x){chunk[used++]=char(x);if(used==sizeof(chunk)){emit(chunk,used);used=0;}};
  auto num=[&](uint64_t x,unsigned count){for(unsigned j=0;j<count;j++)byte((x>>(8*j))&255);};
  const char magic[]="NFSRAW1\n";for(unsigned i=0;i<8;i++)byte(magic[i]);num(meta.length(),4);for(unsigned i=0;i<meta.length();i++)byte(meta[i]);
  for(size_t i=0;i<imuCount;i++){auto& r=imu[i];num(r.us,8);num(r.sequence,4);for(unsigned j=0;j<7;j++)byte(r.bytes[j]);byte(0);}
  for(size_t i=0;i<gpsCount;i++){auto& r=gps[i];num(r.us,8);for(unsigned j=0;j<92;j++)byte(r.pvt[j]);num(r.backlog,4);}
  for(size_t i=0;i<clockCount;i++){auto& r=clocks[i];num(r.before,8);num(r.after,8);num(r.ticks,4);}
  for(size_t i=0;i<eventCount;i++){auto& r=events[i];num(r.us,8);num(r.code,4);num(r.value,4);}
  if(used)emit(chunk,used);
 }
 template<class Sink> void csv(Sink emit,const String& boot){
  String chunk;chunk.reserve(6000);
  chunk="# NeedForSpeed synchronized capture v1\n# boot_id="+boot+" session_id="+String(id)+" start_host_us="+String((unsigned long long)start)+" end_host_us="+String((unsigned long long)end)+"\n# "+json()+"\n";
  chunk+="# IMU nominal 240Hz each; +/-16g scale=0.000488 g/count; +/-2000dps scale=0.070 degrees/s/count; raw sensor axes\n# FIFO timestamps preserve sensor clock (nominal 21.75 us/tick); tag bits[2:1] identify time slot; INTERNAL_FREQ_FINE_raw="+String(freqFine)+"\n# CLOCK rows bound sensor timestamp read between two ESP monotonic times. GNSS host time is decoded-message receipt, NOT measurement time; iTOW is measurement epoch. Transport/fusion latency still needs estimation.\n# Raw FIFO and PVT are retained. PVT hex is all 92 payload bytes, including position/accuracy/flags/UTC/nano. Rows are grouped by kind; sort by host_us only for receipt order. Use FIFO timestamps for IMU sample timing.\n# Events: 1=start,2=stop,3=standing,4=walking,5=steady_run,6=acceleration,7=deceleration,8=turn,9=mount_adjustment,10=other,90=FIFO_overrun,91=IMU_lost,92=clipping,93=IMU_reinitialized\n";
  chunk+="kind,host_us,host_end_us,sequence,tag,sensor_ticks,raw_x,raw_y,raw_z,gnss_itow_ms,fix_valid,fix_type,satellites,speed_mm_s,sacc_mm_s,north_mm_s,east_mm_s,down_mm_s,lat_deg,lon_deg,hacc_mm,vacc_mm,heading_deg,heading_accuracy_deg,pdop,gnss_flags,raw_pvt_hex,event_code,detail\n";
  auto row=[&](String* c){for(unsigned k=0;k<29;k++){if(k)chunk+=',';chunk+=c[k];}chunk+='\n';if(chunk.length()>4096){emit(chunk);chunk="";}};
  for(size_t i=0;i<imuCount;i++){
   String c[29];auto& r=imu[i];unsigned tag=r.bytes[0]>>3;c[0]=tag==1?"IMU_G":tag==2?"IMU_A":tag==4?"IMU_TS":"IMU_OTHER";c[1]=String((unsigned long long)r.us);c[3]=String(r.sequence);c[4]=String(r.bytes[0]);
   if(tag==4)c[5]=String(gnss::u32(r.bytes+1));else for(unsigned k=0;k<3;k++)c[6+k]=String(int16_t(uint16_t(r.bytes[1+2*k])|uint16_t(r.bytes[2+2*k])<<8));row(c);
  }
  const char hex[]="0123456789abcdef";
  for(size_t i=0;i<gpsCount;i++){
   String c[29];auto& r=gps[i];auto b=r.pvt;c[0]="GNSS";c[1]=String((unsigned long long)r.us);c[3]=String((unsigned)i);c[9]=String(gnss::u32(b));c[10]=String(((b[21]&1)&&(b[20]==2||b[20]==3))?1:0);c[11]=String(b[20]);c[12]=String(b[23]);c[13]=String(gnss::i32(b+60));c[14]=String(gnss::u32(b+68));c[15]=String(gnss::i32(b+48));c[16]=String(gnss::i32(b+52));c[17]=String(gnss::i32(b+56));c[18]=String(gnss::i32(b+28)*1e-7,7);c[19]=String(gnss::i32(b+24)*1e-7,7);c[20]=String(gnss::u32(b+40));c[21]=String(gnss::u32(b+44));c[22]=String(gnss::i32(b+64)*1e-5,5);c[23]=String(gnss::u32(b+72)*1e-5,5);c[24]=String((uint16_t(b[76])|uint16_t(b[77])<<8)*.01,2);c[25]=String(b[21]);c[26].reserve(184);for(unsigned j=0;j<92;j++){c[26]+=hex[b[j]>>4];c[26]+=hex[b[j]&15];}c[28]=String(r.backlog);row(c);
  }
  for(size_t i=0;i<clockCount;i++){String c[29];auto& r=clocks[i];c[0]="CLOCK";c[1]=String((unsigned long long)r.before);c[2]=String((unsigned long long)r.after);c[5]=String(r.ticks);row(c);}
  for(size_t i=0;i<eventCount;i++){String c[29];auto& r=events[i];c[0]="EVENT";c[1]=String((unsigned long long)r.us);c[27]=String(r.code);c[28]=String(r.value);row(c);}
  if(chunk.length())emit(chunk);
 }
};
}
