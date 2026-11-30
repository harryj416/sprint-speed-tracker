#include "../motion.h"
#include <cassert>
#include <iostream>
int main(){
 motion::Run r;r.begin(0);for(unsigned t=0;t<=10000;t+=100)r.sample(t,10,true,false,100);r.end(10000);assert(std::abs(r.distance-100)<1e-8);assert(r.covered==10000&&r.missing(10000)==0);
 r.begin(0);r.sample(100,0,true,false,100);r.sample(200,2,true,false,100);r.sample(300,4,true,false,100);r.end(350);assert(std::abs(r.distance-.4)<1e-8);assert(r.missing(350)==150);
 r.begin(0);r.sample(0,5,true,false,100);r.sample(100,5,true,false,100);r.sample(200,0,false,false,100);r.sample(300,5,true,false,100);r.sample(400,5,true,false,100);r.sample(1400,5,true,false,1000);r.end(1400);assert(r.distance==1);assert(r.covered==200);assert(r.missing(1400)==1200);
 r.begin(0);r.sample(0,5,true,false,100);r.sample(120,5,true,false,100);assert(r.distance==.5);r.end(120);r.sample(220,5,true,false,100);assert(r.distance==.5);
 motion::Filter f;assert(f.update(3,4,.1,100)==5);double spike=f.update(100,100,.1,200);assert(f.limited&&spike<6);f.reset();assert(f.update(0,0,.1,300)==0);for(unsigned t=400;t<=2000;t+=100)assert(f.update(0,0,.1,t)==0);
 f.update(2,0,.1,2100);double recovered=f.update(10,0,.1,3000);assert(recovered==10&&!f.limited);
 motion::Responsive light;assert(light.update(0,0,0)==0);
 assert(std::abs(light.update(10,0,100)-9)<1e-9);assert(light.update(10,0,200)==10);
 assert(std::abs(light.update(0,0,300)-1)<1e-9);assert(light.update(0,0,400)==0);
 assert(light.update(100,0,500)==90); // no acceleration cap
 light.reset();assert(light.update(3,4,600)==5);assert(light.update(0,0,1000)==0);
 motion::Responsive ramp;ramp.update(0,0,0);for(unsigned i=1;i<=20;i++)assert(std::abs(ramp.update(i,0,i*100)-(i-.1))<1e-9);
 std::cout<<"PASS: constant speed, acceleration integration, missing intervals, timer edges, GNSS dt, stop freeze, outlier limiting, stationary and gap reset.\n";
}
