#pragma once
#include <cmath>
#include <stdint.h>
namespace inertial {
struct Vec {
 double x=0,y=0,z=0;
 Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
 Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
 Vec operator*(double s)const{return {x*s,y*s,z*s};}
 double norm()const{return std::sqrt(x*x+y*y+z*z);}
 static Vec cross(Vec a,Vec b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
};
struct Quaternion {
 double w=1,x=0,y=0,z=0;
 void normalize(){double n=std::sqrt(w*w+x*x+y*y+z*z);w/=n;x/=n;y/=n;z/=n;}
 Quaternion operator*(Quaternion b)const{return {w*b.w-x*b.x-y*b.y-z*b.z,w*b.x+x*b.w+y*b.z-z*b.y,w*b.y-x*b.z+y*b.w+z*b.x,w*b.z+x*b.y-y*b.x+z*b.w};}
 Vec rotate(Vec a)const{Vec u{x,y,z},t=Vec::cross(u,a)*2;return a+t*w+Vec::cross(u,t);}
 void advance(Vec omega,double dt){double angle=omega.norm()*dt;if(angle<1e-12)return;double s=std::sin(angle*.5)/omega.norm();*this=*this*Quaternion{std::cos(angle*.5),omega.x*s,omega.y*s,omega.z*s};normalize();}
 static Quaternion alignGravity(Vec g){g=g*(1/g.norm());Quaternion q;if(g.z<-.999999)q={0,1,0,0};else q={1+g.z,g.y,-g.x,0};q.normalize();return q;}
};
struct Velocity {
 enum State { Idle, Calibrating, Running, Stopped, Invalid };
 State state=Idle;Quaternion orientation;Vec velocity,linear,bias,previousAccel;
 Vec sumA,sumG,meanA,meanG;unsigned samples=0;double gravity=9.80665;
 uint32_t calibrationStart=0,last=0,zeroAt=0;bool previous=false;
 const char* reason="Press Zero while stationary";
 bool active()const{return state==Calibrating||state==Running;}
 const char* name()const{switch(state){case Calibrating:return "calibrating";case Running:return "running";case Stopped:return "stopped";case Invalid:return "invalid";default:return "idle";}}
 void resetWindow(uint32_t us){calibrationStart=us;samples=0;sumA={};sumG={};meanA={};meanG={};}
 void zero(uint32_t us){state=Calibrating;reason="Keep still for one second";velocity={};linear={};previousAccel={};bias={};orientation={};previous=false;last=us;zeroAt=0;resetWindow(us);}
 void stop(){if(active()){state=Stopped;reason="Test stopped; Zero to restart";}previous=false;}
 void fail(const char* why){if(active()){state=Invalid;reason=why;previous=false;}}
 void tick(uint32_t us){if(active()&&uint32_t(us-last)>50000)fail("Sample gap; hold still and Zero again");}
 void sample(uint32_t us,Vec aG,Vec gyroDps){
  if(!active())return;
  if(!std::isfinite(aG.norm())||!std::isfinite(gyroDps.norm())){fail("Invalid motion sample; Zero again");return;}
  uint32_t elapsed=us-last;last=us;
  if(elapsed>50000){fail("Sample gap; hold still and Zero again");return;}
  if(state==Calibrating){
   bool stable=aG.norm()>.8&&aG.norm()<1.2&&gyroDps.norm()<5;
   if(samples){stable=stable&&(aG-meanA).norm()<.025&&(gyroDps-meanG).norm()<1.0;}
   if(!stable){resetWindow(us);reason="Movement detected; keep still for one second";return;}
   sumA=sumA+aG;sumG=sumG+gyroDps;samples++;meanA=sumA*(1.0/samples);meanG=sumG*(1.0/samples);
   if(uint32_t(us-calibrationStart)>=1000000&&samples>=150){
    orientation=Quaternion::alignGravity(meanA);gravity=meanA.norm()*9.80665;bias=meanG;
    zeroAt=us;state=Running;reason="IMU-only estimate; drift grows with time";previous=false;
   }
   return;
  }
  if(elapsed==0)return;
  double dt=elapsed*1e-6;
  Vec omega=(gyroDps-bias)*(3.141592653589793/180.0);
  orientation.advance(omega,dt);
  // Rotate current specific force using current attitude; remove baseline gravity.
  linear=orientation.rotate(aG*9.80665)-Vec{0,0,gravity};
  if(previous)velocity=velocity+(previousAccel+linear)*(.5*dt);
  else velocity=velocity+linear*dt;
  previousAccel=linear;previous=true;
 }
};
}
