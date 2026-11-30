#include "../acceleration.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){using S=acceleration::Session;S s;assert(s.begin(0,10));for(int i=1;i<=20;i++)s.sample(i*100,100,0,0,.1,true,true);assert(s.state==S::Armed);
 for(int i=21;i<80&&s.active();i++){double t=(i*100-2000)/1000.0;s.sample(i*100,100,3*t,0,.1,true,false);}assert(s.state==S::Complete);assert(std::abs(s.launch-2)<.12);assert(std::abs(s.finish-s.launch-std::sqrt(20.0/3))<.12);assert(s.distance==10);
 S east;east.begin(0,10);for(int i=1;i<=20;i++)east.sample(i*100,100,0,0,.1,true,true);for(int i=21;i<80&&east.active();i++)east.sample(i*100,100,0,3*(i*.1-2),.1,true,false);assert(std::abs(east.finish-s.finish)<.001);
 S moving;moving.begin(0,10);for(int i=1;i<100;i++)moving.sample(i*100,100,2,0,.1,true,false);assert(moving.state==S::Still&&moving.distance==0);
 S spike;spike.begin(0,10);for(int i=1;i<=20;i++)spike.sample(i*100,100,0,0,.1,true,true);spike.sample(2100,100,3,0,.1,true,false);spike.sample(2200,100,0,0,.1,true,true);assert(spike.state==S::Armed&&spike.distance==0);
 S gap;gap.begin(0,10);for(int i=1;i<=20;i++)gap.sample(i*100,100,0,0,.1,true,true);for(int i=21;i<30;i++)gap.sample(i*100,100,3*(i*.1-2),0,.1,true,false);assert(gap.state==S::Running);gap.tick(3501);assert(gap.state==S::Interrupted);
 S invalid;assert(!invalid.begin(0,NAN));assert(!invalid.begin(0,0));
 std::cout<<"PASS live launch extrapolation, retrospective distance, analytic 10m crossing, axis rotation, still gate, spike rejection and stale interruption\n";
}
