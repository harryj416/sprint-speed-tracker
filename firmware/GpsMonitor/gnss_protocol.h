#pragma once
#include <stdint.h>
#include <stddef.h>
#include <vector>
#include <string>
#include <cstring>
#include <cstdlib>

namespace gnss {
inline uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline int32_t i32(const uint8_t* p){uint32_t u=u32(p);int32_t v;std::memcpy(&v,&u,4);return v;}
inline void put(std::vector<uint8_t>& v,uint32_t n,int bytes){for(int i=0;i<bytes;i++)v.push_back((n>>(8*i))&255);}
inline std::vector<uint8_t> packet(uint8_t cls,uint8_t id,const std::vector<uint8_t>& payload){
 std::vector<uint8_t> v={0xb5,0x62,cls,id};put(v,payload.size(),2);v.insert(v.end(),payload.begin(),payload.end());uint8_t a=0,b=0;for(size_t i=2;i<v.size();i++){a+=v[i];b+=a;}v.push_back(a);v.push_back(b);return v;
}
// RAM only. Reapplied after receiver identification on each ESP boot.
inline std::vector<uint8_t> fastConfig(){
 std::vector<uint8_t> p={0,1,0,0};
 put(p,0x30210001,4);put(p,100,2); // measurement interval, ms
 put(p,0x30210002,4);put(p,1,2); // one navigation solution per measurement
 put(p,0x20910007,4);put(p,1,1); // NAV-PVT on UART1 every solution
 put(p,0x209100c5,4);put(p,10,1); // GSV every tenth solution, reduce serial load
 return packet(0x06,0x8a,p);
}
struct Rate {
 uint32_t epoch=0,arrival=0,sequence=0,delta=0,sum=0;uint16_t intervals[32]={};unsigned count=0,index=0;bool seen=false;
 bool observe(uint32_t t,uint32_t now,uint32_t period){
  if(t>=period)return false;
  if(!seen){seen=true;epoch=t;arrival=now;sequence++;return true;}
  if(t==epoch)return false;
  uint32_t d=(t+period-epoch)%period;
  if(d>10000){count=index=sum=0;delta=0;epoch=t;arrival=now;sequence++;return true;}
  delta=d;epoch=t;arrival=now;sequence++;
  if(count==32)sum-=intervals[index];else count++;
  intervals[index]=d;sum+=d;index=(index+1)%32;return true;
 }
 double hz()const{return sum?1000.0*count/sum:0;}
 bool fresh(uint32_t now)const{return seen && uint32_t(now-arrival)<1500;}
};
inline bool utcMillis(const std::string& s,uint32_t& result){
 if(s.size()<6)return false;for(int i=0;i<6;i++)if(s[i]<'0'||s[i]>'9')return false;
 int h=(s[0]-'0')*10+s[1]-'0',m=(s[2]-'0')*10+s[3]-'0',sec=(s[4]-'0')*10+s[5]-'0';if(h>23||m>59||sec>59)return false;
 unsigned ms=0;if(s.size()>6){if(s[6]!='.'||s.size()==7)return false;unsigned factor=100;for(size_t i=7;i<s.size();i++){if(s[i]<'0'||s[i]>'9')return false;ms+=(s[i]-'0')*factor;factor/=10;}}
 result=((h*60+m)*60+sec)*1000+ms;return true;
}
struct Pvt {
 uint32_t tow=0,sAcc=0;int32_t speed=0,north=0,east=0,down=0;uint8_t fixType=0,satellites=0;bool valid=false;
 bool decode(const uint8_t* p,size_t n){if(n!=92)return false;tow=u32(p);if(tow>=604800000)return false;fixType=p[20];satellites=p[23];valid=(p[21]&1) && (fixType==2||fixType==3);north=i32(p+48);east=i32(p+52);down=i32(p+56);speed=i32(p+60);sAcc=u32(p+68);return true;}
};
// Demultiplexes NMEA text and checksum-validated UBX without binary bytes entering the text parser.
class Decoder {
 std::vector<uint8_t> frame;std::string line;uint32_t lastByte=0;size_t expected=0;
 public:
 uint32_t bad=0;
 template<class Text,class Binary>void feed(uint8_t c,uint32_t now,Text text,Binary binary){
  if(!frame.empty() && uint32_t(now-lastByte)>250){frame.clear();expected=0;bad++;}
  lastByte=now;
  if(!frame.empty()){
   if(frame.size()==1 && c!=0x62){frame.clear();if(c==0xb5){frame.push_back(c);return;}}
   else{
    frame.push_back(c);
    if(frame.size()==6){expected=size_t(frame[4])+(size_t(frame[5])<<8)+8;if(expected>2056){frame.clear();expected=0;bad++;return;}}
    if(expected && frame.size()==expected){uint8_t a=0,b=0;for(size_t i=2;i<frame.size()-2;i++){a+=frame[i];b+=a;}if(a==frame[frame.size()-2]&&b==frame.back())binary(frame[2],frame[3],frame.data()+6,frame.size()-8);else bad++;frame.clear();expected=0;}
    return;
   }
  }
  if(c==0xb5){frame.push_back(c);line.clear();return;}
  if(c=='$'){line="$";return;}
  if(line.empty())return;
  if(c=='\n'){text(line);line.clear();}
  else if(c!='\r'){if(line.size()<255)line+=char(c);else{line.clear();bad++;}}
 }
};
}
