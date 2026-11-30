#pragma once
#include <cmath>
#include <algorithm>
#include <stdint.h>
namespace acceleration {
struct Session {
 enum State{Idle,Still,Armed,Running,Complete,Cancelled,Interrupted};State state=Idle;
 struct Point{double t,n,e;};Point history[16];unsigned count=0;
 double target=10,distance=0,launch=0,finish=0,dn=1,de=0,previousSpeed=0,previousT=0,time=0,candidate=-1;
 uint32_t start=0,last=0,stillAt=0;bool previous=false,stillSeen=false;
 bool active()const{return state==Still||state==Armed||state==Running;}
 const char* name()const{switch(state){case Still:return "still";case Armed:return "armed";case Running:return "running";case Complete:return "complete";case Cancelled:return "cancelled";case Interrupted:return "interrupted";default:return "idle";}}
 bool begin(uint32_t now,double metres){if(active()||!std::isfinite(metres)||metres<1||metres>1000)return false;*this=Session();start=last=now;target=metres;state=Still;return true;}
 void stop(){if(active())state=Cancelled;}
 void tick(uint32_t now){if(active()&&(now-start>=180000||(state==Running&&now-last>500)))state=Interrupted;}
 void segment(double t,double speed){
  speed=std::max(0.0,speed);if(t<=previousT)return;double dt=t-previousT,d=(previousSpeed+speed)*dt*.5;
  if(distance+d>=target){double rem=target-distance,a=(speed-previousSpeed)/dt,root=std::sqrt(std::max(0.0,previousSpeed*previousSpeed+2*a*rem));double cross=previousSpeed+root>0?2*rem/(previousSpeed+root):dt;finish=previousT+std::max(0.0,std::min(dt,cross));distance=target;state=Complete;}
  else distance+=d;previousT=t;previousSpeed=speed;
 }
 void sample(uint32_t now,uint32_t ms,double n,double e,double accuracy,bool valid,bool imuStill){
  if(!active())return;bool continuous=previous&&ms>0&&ms<=300&&now-last<=500;
  time=(now-start)/1000.0;if(continuous)time=previousT+ms/1000.0; // running time is driven by measurement spacing
  if(!valid||!std::isfinite(n)||!std::isfinite(e)||!std::isfinite(accuracy)||accuracy<0||accuracy>.75||(!continuous&&state==Running)){if(state==Running)state=Interrupted;else{state=Still;stillSeen=false;candidate=-1;count=0;}previous=false;last=now;return;}
  if(state!=Running)time=(now-start)/1000.0;
  double speed=std::hypot(n,e);
  if(state==Still){if(continuous&&speed<=.35&&accuracy<=.5&&imuStill){if(!stillSeen){stillSeen=true;stillAt=now;}if(now-stillAt>=1000){state=Armed;count=0;candidate=-1;}}else stillSeen=false;}
  if(state==Armed){
   if(!continuous){state=Still;stillSeen=false;count=0;candidate=-1;}
   else{
    if(count==16){for(unsigned i=1;i<16;i++)history[i-1]=history[i];count--;}
    history[count++]={time,n,e};
    if(speed-accuracy>.35){if(candidate<0)candidate=time;}else candidate=-1;
    if(candidate>=0&&time-candidate>=.199&&speed-accuracy>.8&&accuracy<=.5){
     double sn=0,se=0;for(unsigned i=count>3?count-3:0;i<count;i++){sn+=history[i].n;se+=history[i].e;}double len=std::hypot(sn,se);if(len<=0)return;dn=sn/len;de=se/len;
     double st=0,sv=0,stt=0,stv=0;unsigned k=0;for(unsigned i=0;i<count;i++)if(history[i].t>=candidate-.10001){double t=history[i].t-candidate,v=history[i].n*dn+history[i].e*de;st+=t;sv+=v;stt+=t*t;stv+=t*v;k++;}
     double det=k*stt-st*st,a=det>1e-9?(k*stv-st*sv)/det:0,intercept=k?(sv-a*st)/k:0;
     launch=(a>.5&&a<20)?candidate-intercept/a:candidate;
     launch=std::max(history[0].t,std::max(candidate-.6,std::min(candidate,launch)));
     state=Running;distance=0;previousT=launch;previousSpeed=0;
     for(unsigned i=0;i<count&&state==Running;i++)if(history[i].t>launch)segment(history[i].t,history[i].n*dn+history[i].e*de);
    }
   }
  }else if(state==Running){double forward=n*dn+e*de;if(speed>2&&forward/speed<.5){state=Interrupted;}else segment(time,forward);}
  if(state!=Running)previousT=time;previous=true;last=now;
 }
};
}
