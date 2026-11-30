#include "../inertial_velocity.h"
#include <cassert>
#include <iostream>
using inertial::Vec;using inertial::Velocity;
void calibrate(Velocity& s,uint32_t& t,Vec a={0,0,1},Vec g={}){s.zero(t);for(int i=0;i<251;i++){t+=4000;s.sample(t,a,g);}assert(s.state==Velocity::Running);}
void near(double x,double target,double tol=1e-6){assert(std::abs(x-target)<tol);}
int main(){
 Velocity s;uint32_t t=100;calibrate(s,t);
 for(int i=0;i<250;i++){t+=4000;s.sample(t,{1/9.80665,0,1},{});}near(s.velocity.x,1,.003);
 for(int i=0;i<250;i++){t+=4000;s.sample(t,{0,0,1},{});}near(s.velocity.x,1); // trapezoid transition half sample
 for(int i=0;i<250;i++){t+=4000;s.sample(t,{-1/9.80665,0,1},{});}near(s.velocity.x,0,.003);
 for(int i=0;i<250;i++){t+=4000;s.sample(t,{0,0,1},{});}near(s.velocity.x,0,.003);assert(s.velocity.norm()<.003);
 // Reset clears previous velocity and estimates gyro bias + arbitrary static gravity direction.
 calibrate(s,t,{.3,.4,std::sqrt(.75)},{.3,-.2,.1});
 for(int i=0;i<1000;i++){t+=4000;s.sample(t,{.3,.4,std::sqrt(.75)},{.3,-.2,.1});}assert(s.velocity.norm()<1e-9);
 // Rotate 90 degrees around Y in one second, without translation. Gravity must not create velocity.
 calibrate(s,t);for(int i=1;i<=250;i++){double a=i*.004*3.141592653589793/2;t+=4000;s.sample(t,{-std::sin(a),0,std::cos(a)},{0,90,0});}assert(s.velocity.norm()<1e-9);
 // Quaternion antiparallel gravity initialization.
 calibrate(s,t,{0,0,-1});for(int i=0;i<20;i++){t+=4000;s.sample(t,{0,0,-1},{});}assert(s.velocity.norm()<1e-9);
 // Lost samples invalidate the test and must not be silently bridged.
 s.tick(t+50001);assert(s.state==Velocity::Invalid);s.sample(t+60000,{0,0,-1},{});assert(s.state==Velocity::Invalid);
 calibrate(s,t);s.sample(t+4000,{NAN,0,1},{});assert(s.state==Velocity::Invalid);
 // Calibration does not finish while the assembly is actively moving.
 s.zero(t);for(int i=0;i<500;i++){t+=4000;s.sample(t,{0,0,1},{0,0,30});}assert(s.state==Velocity::Calibrating);
 s.stop();assert(s.state==Velocity::Stopped);
 // micros() rollover preserves short intervals.
 t=0xfff00000;calibrate(s,t);for(int i=0;i<250;i++){t+=4000;s.sample(t,{0,0,1},{});}assert(s.state==Velocity::Running);assert(s.velocity.norm()<1e-9);
 std::cout<<"PASS inertial zero, tilt/gravity, gyro bias, accelerate/coast/brake, gaps, movement rejection, rollover\n";
}
