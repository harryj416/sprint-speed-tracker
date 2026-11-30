#pragma once
#include <cmath>
#include <stdint.h>
namespace motion {
// Conservative experimental GNSS-only vector smoother; no COM correction.
struct Filter {
 bool ready=false,limited=false; double north=0,east=0;uint32_t time=0;
 void reset(){ready=false;limited=false;}
 double update(double n,double e,double accuracy,uint32_t now){
  limited=false;double dt=uint32_t(now-time)/1000.0;
  if(!ready||dt>0.3||dt<=0){north=n;east=e;ready=true;}
  else {
   double dn=n-north,de=e-east,length=std::hypot(dn,de),limit=12.0*dt;
   if(length>limit){dn*=limit/length;de*=limit/length;limited=true;}
   double tau=0.12+0.10*accuracy;if(tau>0.5)tau=0.5;
   double alpha=dt/(tau+dt);north+=alpha*dn;east+=alpha*de;
  }
  time=now;return std::hypot(north,east);
 }
};
// Two-tap vector filter: no acceleration limit, no accumulated filter lag.
struct Responsive {
 bool ready=false;double previousNorth=0,previousEast=0;uint32_t time=0;
 void reset(){ready=false;}
 double update(double n,double e,uint32_t now){
  double outN=n,outE=e;
  uint32_t dt=now-time;
  if(ready&&dt>0&&dt<=300){outN=0.9*n+0.1*previousNorth;outE=0.9*e+0.1*previousEast;}
  previousNorth=n;previousEast=e;time=now;ready=true;
  return std::hypot(outN,outE);
 }
};
struct Run {
 bool active=false,hasResult=false,previous=false;uint32_t start=0,stop=0,last=0,covered=0;double distance=0,previousSpeed=0;unsigned limited=0;
 void begin(uint32_t now){active=true;hasResult=true;previous=false;start=now;stop=now;last=now;covered=0;distance=0;limited=0;}
 void sample(uint32_t now,double speed,bool valid,bool constrained,uint32_t measurementMs=0){
  if(!active)return;
  if(constrained)limited++;
  if(valid&&previous){uint32_t dt=now-last;if(dt<=300&&measurementMs<=300){distance+=0.5*(previousSpeed+speed)*(measurementMs?measurementMs:dt)/1000.0;covered+=dt;}}
  previous=valid;last=now;previousSpeed=speed;
 }
 void end(uint32_t now){active=false;stop=now;previous=false;}
 uint32_t elapsed(uint32_t now)const{return hasResult?uint32_t((active?now:stop)-start):0;}
 uint32_t missing(uint32_t now)const{uint32_t total=elapsed(now);return total>covered?total-covered:0;}
};
}
