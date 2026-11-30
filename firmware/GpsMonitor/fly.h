#pragma once
#include <cmath>
#include <algorithm>
#include <stdint.h>
namespace fly {
// Device-side state and complete bounded trace; browser polling never integrates distance.
struct Point { uint32_t ms; float speed; };
struct Session {
 enum State { Idle, Armed, Flying, Complete, Cancelled, Interrupted };
 State state=Idle; unsigned id=0; double low=6,high=7,target=30,distance=0,prevSpeed=0,peak=6/0.9;
 unsigned stage=0;bool qualifying=false;
 double threshold(unsigned step)const{return peak*(1-std::pow(1-low/peak,step/4.0));}
 uint32_t start=0,last=0,zoneStart=0,finish=0,confirmation=0; bool previous=false;
 static constexpr unsigned capacity=3001; Point points[capacity]; unsigned count=0;
 bool active()const{return state==Armed||state==Flying;}
 const char* name()const{switch(state){case Armed:return "armed";case Flying:return "flying";case Complete:return "complete";case Cancelled:return "cancelled";case Interrupted:return "interrupted";default:return "idle";}}
 bool begin(uint32_t now,double lo,double hi,double metres,double maximum=0){
  if(maximum==0)maximum=lo/0.9;
  if(!std::isfinite(maximum)||maximum<=lo||maximum>30)return false;
  if(active()||!std::isfinite(lo)||!std::isfinite(hi)||!std::isfinite(metres)||lo<0.5||hi<lo||hi>20||metres<5||metres>1000)return false;
  peak=maximum;stage=0;qualifying=false;state=Armed;id++;low=lo;high=hi;target=metres;distance=0;start=last=now;zoneStart=finish=confirmation=0;previous=false;count=0;return true;
 }
 void stop(uint32_t now){if(active()){state=Cancelled;finish=now-start;previous=false;}}
 void tick(uint32_t now){if(active()&&(now-start>=300000||(state==Flying&&now-last>500))){state=Interrupted;finish=now-start;previous=false;}}
 void sample(uint32_t now,uint32_t dt,double speed,double accuracy,bool valid){
  if(!active())return;
  valid=valid&&std::isfinite(speed)&&speed>=0&&std::isfinite(accuracy)&&accuracy>=0;
  if(count>=capacity){state=Interrupted;finish=now-start;return;}
  points[count++]={uint32_t(now-start),valid?float(speed):float(NAN)};
  bool continuous=previous&&dt>0&&dt<=300&&now-last<=500;
  if(state==Flying){
   if(!valid||!continuous){state=Interrupted;finish=now-start;}
   else {
    double segment=(prevSpeed+speed)*0.5*dt/1000.0;
    if(distance+segment>=target){
     // Solve the crossing within a linearly varying velocity interval.
     double seconds=dt/1000.0,remaining=target-distance,a=(speed-prevSpeed)/seconds;
     double root=std::sqrt(std::max(0.0,prevSpeed*prevSpeed+2*a*remaining));
     double crossing=(prevSpeed+root)>0?2*remaining/(prevSpeed+root):seconds;
     double fraction=std::max(0.0,std::min(1.0,crossing/seconds));
     finish=uint32_t(last-start+fraction*uint32_t(now-last));distance=target;state=Complete;
    }else distance+=segment;
   }
  }else{
   // Receiver uncertainty is a confidence heuristic, not a guaranteed bound.
   if(valid&&accuracy<=0.5&&speed-accuracy>=low){
    confirmation=continuous&&qualifying?confirmation+dt:0;
    qualifying=true;
    if(confirmation>=300){state=Flying;stage=4;zoneStart=now-start;distance=0;}
   }else {confirmation=0;qualifying=false;}
   if(valid&&accuracy<=0.5&&state==Armed){
    for(unsigned step=1;step<=3;step++)if(speed-accuracy>=threshold(step)&&stage<step)stage=step;
   }
  }
  previous=valid;prevSpeed=speed;last=now;
 }
};
}
