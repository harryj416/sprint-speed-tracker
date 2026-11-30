#pragma once
#include <Arduino.h>
#include <SPI.h>
#include "inertial_velocity.h"
#include "capture.h"
// LSM6DSV, ST DS13476 rev5. Live diagnostic uses output registers; capture uses timestamped hardware FIFO.
namespace imu {
constexpr uint8_t CS=7,INT=8;
volatile uint32_t edges=0;
void ARDUINO_ISR_ATTR interrupt(){edges++;}
struct Sensor {
 bool detected=false,configured=false;uint8_t identity=0;uint32_t count=0,lastUs=0,checkAt=0,rateAt=0,rateCount=0;float hz=0;
 capture::Recorder* recording=nullptr;bool fifoOn=false;uint64_t lastClock=0,lastFifo=0;
 inertial::Velocity test;
 float accel[3]={},gyro[3]={};
 const char* error="Not checked";
 void read(uint8_t reg,uint8_t* data,unsigned n){
  SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE3));digitalWrite(CS,LOW);
  SPI.transfer(reg|0x80);for(unsigned i=0;i<n;i++)data[i]=SPI.transfer(0);
  digitalWrite(CS,HIGH);SPI.endTransaction();
 }
 uint8_t get(uint8_t reg){uint8_t b;read(reg,&b,1);return b;}
 void put(uint8_t reg,uint8_t b){SPI.beginTransaction(SPISettings(1000000,MSBFIRST,SPI_MODE3));digitalWrite(CS,LOW);SPI.transfer(reg&0x7f);SPI.transfer(b);digitalWrite(CS,HIGH);SPI.endTransaction();}
 void drainRecording(){
  if(!fifoOn||!recording||!recording->active)return;
  uint8_t status[2];read(0x1b,status,2);unsigned words=status[0]|((status[1]&1)<<8);
  if(status[1]&0x48)recording->overrun(esp_timer_get_time(),status[1]);
  for(unsigned i=0;i<words;i++){uint8_t b[7];read(0x78,b,7);uint64_t now=esp_timer_get_time();recording->fifo(now,b);lastFifo=now;}
  uint64_t now=esp_timer_get_time();
  if(now-lastClock>=100000){uint8_t b[4];uint64_t before=esp_timer_get_time();read(0x40,b,4);uint64_t after=esp_timer_get_time();recording->clock(before,after,gnss::u32(b));lastClock=now;}
  if(now-lastFifo>500000){recording->event(now,91);recording->stop(now,"IMU FIFO stopped; recording ended");}
 }
 bool startRecording(capture::Recorder& r){
  if(!configured)return false;
  test.stop();put(0x0a,0);put(0x09,0x77);put(0x50,get(0x50)|0x40);r.freqFine=get(0x4f);put(0x0a,0x46);
  fifoOn=get(0x09)==0x77&&get(0x0a)==0x46&&(get(0x50)&0x40);
  if(!fifoOn){put(0x0a,0);return false;}
  recording=&r;lastClock=0;lastFifo=esp_timer_get_time();drainRecording();return true;
 }
 void stopRecording(){drainRecording();put(0x0a,0);put(0x09,0);fifoOn=false;recording=nullptr;}
 bool configure(){
  if(recording&&recording->active){recording->event(esp_timer_get_time(),93);recording->stop(esp_timer_get_time(),"Sensor reset; recording ended");}fifoOn=false;recording=nullptr;
  identity=get(0x0f);detected=identity==0x70;configured=false;test.fail("Sensor reinitialized; Zero again");
  if(!detected){error="No LSM6DSV reply; check power and SPI wiring";return false;}
  put(0x12,0x01); // reset, bounded wait
  uint32_t at=millis();while(get(0x12)&1){if(millis()-at>100){error="Sensor reset timed out";return false;}delay(1);}
  put(0x12,0x44); // block data update and register auto-increment
  put(0x15,0x04); // gyro +/-2000 degrees/s, 0.070 degrees/s/LSB
  put(0x17,0x03); // accelerometer +/-16g, 0.000488 g/LSB
  put(0x0d,0x01); // accelerometer data-ready on INT1 (GPIO8)
  put(0x10,0x07);put(0x11,0x07); // high performance, nominal 240Hz each
  configured=get(0x12)==0x44&&get(0x15)==4&&get(0x17)==3&&get(0x0d)==1&&get(0x10)==7&&get(0x11)==7;
  error=configured?"Reading motion; diagnostic only":"Configuration readback failed";
  rateAt=millis();rateCount=count;return configured;
 }
 void begin(){pinMode(CS,OUTPUT);digitalWrite(CS,HIGH);pinMode(INT,INPUT_PULLDOWN);SPI.begin(5,6,4,CS);attachInterrupt(digitalPinToInterrupt(INT),interrupt,RISING);delay(20);configure();checkAt=millis();}
 static int16_t signed16(const uint8_t* b){return int16_t(uint16_t(b[0])|uint16_t(b[1])<<8);}
 void tick(){
  if(fifoOn){if(recording&&recording->active)drainRecording();else stopRecording();}
  test.tick(micros());
  uint32_t now=millis();
  if(now-checkAt>=3000){checkAt=now;identity=get(0x0f);if(identity!=0x70){detected=false;configured=false;error="Sensor connection lost";if(recording&&recording->active){recording->event(esp_timer_get_time(),91);recording->stop(esp_timer_get_time(),"IMU disconnected; recording ended");}test.fail("Sensor disconnected; Zero again");}else if(!configured)configure();}
  if(!configured)return;
  uint8_t status=get(0x1e);
  if((status&3)==3){
   uint8_t b[12];read(0x22,b,12);
   for(unsigned i=0;i<3;i++){gyro[i]=signed16(b+2*i)*0.070f;accel[i]=signed16(b+6+2*i)*0.000488f;}
   lastUs=micros();count++;
   test.sample(lastUs,{accel[0],accel[1],accel[2]},{gyro[0],gyro[1],gyro[2]});
  }
  if(now-rateAt>=1000){hz=(count-rateCount)*1000.0f/(now-rateAt);rateAt=now;rateCount=count;}
 }
 String json(){
  bool fresh=configured&&count&&uint32_t(micros()-lastUs)<500000;
  String j="{\"detected\":"+String(detected?"true":"false")+",\"configured\":"+String(configured?"true":"false")+",\"fresh\":"+String(fresh?"true":"false")+",\"identity\":"+String(identity)+",\"samples\":"+String(count)+",\"readHz\":"+String(hz,1)+",\"interrupts\":"+String(uint32_t(edges))+",\"sampleUs\":"+String(lastUs)+",\"message\":\""+String(error)+"\",\"accelG\":[";
  for(unsigned i=0;i<3;i++){if(i)j+=",";j+=fresh?String(accel[i],4):String("null");}j+="],\"gyroDps\":[";
  for(unsigned i=0;i<3;i++){if(i)j+=",";j+=fresh?String(gyro[i],3):String("null");}j+="],\"velocityTest\":{\"state\":\""+String(test.name())+"\",\"message\":\""+String(test.reason)+"\",\"elapsedMs\":"+String(test.zeroAt?uint32_t((test.state==inertial::Velocity::Running?micros():test.last)-test.zeroAt)/1000:0)+",\"speedMps\":";
  bool usable=fresh&&(test.state==inertial::Velocity::Running||test.state==inertial::Velocity::Stopped);
  j+=usable?String(test.velocity.norm(),4):String("null");j+=",\"velocityMps\":[";
  const double values[]={test.velocity.x,test.velocity.y,test.velocity.z};for(unsigned i=0;i<3;i++){if(i)j+=",";j+=usable?String(values[i],4):String("null");}
  return j+"]}}";
 }
};
}
