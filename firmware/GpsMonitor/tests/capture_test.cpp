#include "../capture_core.h"
#include <cassert>
#include <iostream>
int main(){
 capture::Core c;capture::ImuRow a[10];capture::GpsRow g[5];capture::ClockRow t[5];
 assert(!c.begin(0,false));c.imu=a;c.gps=g;c.clocks=t;c.imuCapacity=10;c.gpsCapacity=5;c.clockCapacity=5;
 assert(c.begin(100,false));uint8_t b[7]={uint8_t(2<<3),1,0,0,0,0,0};c.fifo(200,b);b[0]=1<<3;c.fifo(210,b);b[0]=4<<3;c.fifo(220,b);
 uint8_t p[92]={};p[20]=3;c.gnss(300,p,7);c.clock(301,305,15);c.event(310,5);c.overrun(320,8);
 assert(c.accelCount==1&&c.gyroCount==1&&c.timestampCount==1&&c.gpsCount==1);assert(c.overruns==1);assert(c.gps[0].pvt[20]==3&&c.gps[0].backlog==7);
 c.stop(400);assert(c.end==400&&!c.active&&c.hasData);c.fifo(500,b);assert(c.imuCount==3);assert(!c.begin(600,false));assert(c.begin(600,true));assert(c.id==2&&c.imuCount==0);
 for(int i=0;i<11;i++)c.fifo(610+i,b);assert(!c.active);assert(c.imuCount==10);
 assert(c.begin(1000,true));c.tick(180001000);assert(!c.active);assert(c.end==180001000);
 assert(c.begin(200000000,true,true));assert(c.bench);for(int i=0;i<140;i++)c.event(200000001,3);assert(c.eventCount==128&&c.lostEvents>0);
 c.stop(201000000);assert(c.begin(202000000,true));b[0]=2<<3;b[1]=255;b[2]=127;c.fifo(202001000,b);assert(c.clips==1);
 std::cout<<"PASS capture retention/replacement, raw records, time limit, capacity stop, markers, clipping and overrun flags\n";
}
