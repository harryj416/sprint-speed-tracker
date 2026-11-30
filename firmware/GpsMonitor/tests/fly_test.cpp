#include "../fly.h"
#include <cassert>
#include <iostream>
int main(){
 fly::Session s;assert(!s.begin(0,NAN,7,30));assert(!s.begin(0,8,7,30));assert(s.begin(0,6,7,10));
 s.sample(100,100,5,.1,true);s.sample(200,100,10,.1,true);s.sample(300,100,5,.1,true);assert(s.state==fly::Session::Armed);
 for(unsigned t=400;t<=600;t+=100)s.sample(t,100,6,.2,true);assert(s.state==fly::Session::Armed);
 for(unsigned t=700;t<=1000;t+=100)s.sample(t,100,10,.1,true);assert(s.state==fly::Session::Flying);assert(s.zoneStart==1000);assert(s.distance==0);
 for(unsigned t=1100;t<=2000;t+=100)s.sample(t,100,10,.1,true);assert(s.state==fly::Session::Complete);assert(std::abs(s.distance-10)<1e-8);assert(s.finish==2000);assert(s.points[0].ms==100);
 assert(s.begin(2000,6,7,5));for(unsigned t=2100;t<=2400;t+=100)s.sample(t,100,10,.1,true);assert(s.state==fly::Session::Flying);
 s.sample(2500,100,10,.1,false);assert(s.state==fly::Session::Interrupted);assert(s.distance==0);
 assert(s.begin(3000,6,7,5));for(unsigned t=3100;t<=3400;t+=100)s.sample(t,100,10,.1,true);s.tick(3901);assert(s.state==fly::Session::Interrupted);
 assert(s.begin(4000,6,7,5));s.tick(304000);assert(s.state==fly::Session::Interrupted);
 assert(s.begin(305000,6,7,5));s.stop(305100);assert(s.state==fly::Session::Cancelled);
 // Interpolate finish at constant speed, not the next measurement boundary.
 assert(s.begin(0,6,7,5));for(unsigned t=100;t<=400;t+=100)s.sample(t,100,12,.1,true);
 for(unsigned t=500;t<=900;t+=100)s.sample(t,100,12,.1,true);assert(s.state==fly::Session::Complete);assert(s.finish>=816&&s.finish<=817);
 // No false confirmation across a lost epoch, nor from high uncertainty.
 assert(s.begin(0,6,7,5));s.sample(100,100,10,.1,true);s.sample(200,100,10,.1,true);s.sample(600,400,10,.1,true);assert(s.confirmation==0);s.sample(700,100,10,.6,true);assert(s.confirmation==0);

 s.stop(800);
 // Exponential thresholds map to equal model time increments; tau cancels.
 assert(!s.begin(0,6,7,30,6));assert(!s.begin(0,6,7,30,NAN));
 assert(s.begin(0,6,7,30));double lastTime=0;
 for(unsigned k=1;k<=4;k++){double t=-std::log(1-s.threshold(k)/s.peak);assert(std::abs((t-lastTime)-std::log(10.0)/4)<1e-9);lastTime=t;}
 assert(s.stage==0);s.sample(100,100,s.threshold(1)+.11,.1,true);assert(s.stage==1);
 s.sample(200,100,0,.1,true);assert(s.stage==1); // no repeated cue on speed dips
 s.sample(300,100,s.threshold(3)+.11,.1,true);assert(s.stage==3);
 s.sample(400,100,7,.1,true);assert(s.stage==3);
 s.sample(500,100,7,.1,true);s.sample(600,100,7,.1,true);assert(s.stage==3);
 s.sample(700,100,7,.1,true);assert(s.stage==4);assert(s.state==fly::Session::Flying);s.stop(800);
 assert(s.begin(1000,6,7,30,10));assert(s.peak==10);assert(s.stage==0);
 s.sample(1100,100,7,.8,true);assert(s.stage==0);
 std::cout<<"PASS fly start confidence, full trace, integration, interpolated finish, dropout, cancel, limits\n";
}
