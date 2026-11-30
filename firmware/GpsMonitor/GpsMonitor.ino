#include <Arduino.h>
#include <WiFi.h>
#include "config.h"
#include <WebServer.h>
#include "driver/uart.h"
#include "page.h"
#include "workout_assets.h"
#include "tradingview_asset.h"
#include "gnss_protocol.h"
#include "motion.h"
#include "fly.h"
#include "acceleration.h"
#include "imu.h"

WebServer server(80);
constexpr uart_port_t GPS=UART_NUM_1;
String rawLog;
uint32_t bytesRx=0,validLines=0,badLines=0,lastLine=0,lastGga=0,lastRmc=0;
bool haveGga=false,haveRmc=false,rmcValid=false,havePvt=false,identified=false,configSent=false,rateReadback=false;
int quality=0,satellites=0,protocolMajor=0;
float hdop=0,knots=0;
uint32_t configAt=0,lastPoll=0;unsigned polls=0;
String receiver="Not identified",configState="Waiting for receiver identification",ggaUtc,rmcUtc;
gnss::Decoder decoder;
gnss::Rate pvtRate,nmeaRate;
gnss::Pvt pvt;
motion::Filter smoother;
motion::Run run;
fly::Session flyRun;
acceleration::Session accelRun;uint32_t accelDoneAt=0;
imu::Sensor motionSensor;
capture::Recorder captureData;
bool captureWithFly=false;uint32_t captureFlyDoneAt=0;
String selectedMode="raw",runMode="raw";
bool motionValid=false;
motion::Responsive responsive;
double smoothSpeed=0,responsiveSpeed=0;
double selectedSpeed(){return selectedMode=="smoothed"?smoothSpeed:selectedMode=="responsive"?responsiveSpeed:pvt.speed/1000.0;}
uint32_t lastMotion=0;
String bootId;


String field(const String &s,int n){int begin=0;for(int i=0;i<n;i++){begin=s.indexOf(',',begin);if(begin<0)return "";begin++;}int end=s.indexOf(',',begin);if(end<0)end=s.length();return s.substring(begin,end);}
bool number(const String &s){if(!s.length())return false;char* e;float x=strtof(s.c_str(),&e);return !*e && isfinite(x);}
void logLine(const String& s){rawLog+=s+"\n";if(rawLog.length()>60000){int cut=rawLog.indexOf('\n',rawLog.length()-48000);rawLog.remove(0,cut+1);}}
void sendPacket(const std::vector<uint8_t>& p){uart_write_bytes(GPS,p.data(),p.size());}
String safeText(const uint8_t* p,size_t n){String s;for(size_t i=0;i<n&&p[i];i++){char c=p[i];if(c>=32&&c<=126&&c!='"'&&c!='\\')s+=c;}return s;}
void binaryMessage(uint8_t cls,uint8_t id,const uint8_t* p,size_t n){
 if(cls==0x0a&&id==0x04&&n>=40){
  identified=true;receiver=safeText(p,30)+" / "+safeText(p+30,10);protocolMajor=0;
  for(size_t i=40;i+30<=n;i+=30){String ext=safeText(p+i,30);if(ext.startsWith("PROTVER="))protocolMajor=ext.substring(8).toInt();receiver+=" / "+ext;}
  logLine("# Receiver: "+receiver);
  if(protocolMajor<34)configState="Receiver identified; protocol needs review";
 }
 if(cls==0x05 && n==2 && p[0]==0x06 && p[1]==0x8a && configSent){
  configState=id==1?"10 Hz request acknowledged; verifying measured rate":"Receiver rejected 10 Hz configuration";
  logLine("# "+configState);
  if(id==1){std::vector<uint8_t> q={0,0,0,0};gnss::put(q,0x30210001,4);gnss::put(q,0x30210002,4);sendPacket(gnss::packet(6,0x8b,q));}
 }
 if(cls==6&&id==0x8b&&n>=4){
  int meas=-1,nav=-1;
  for(size_t i=4;i+4<=n;){uint32_t key=gnss::u32(p+i);i+=4;unsigned type=(key>>28)&7;unsigned size=type==1||type==2?1:type==3?2:type==4?4:type==5?8:0;if(!size||i+size>n)break;uint32_t v=0;for(unsigned k=0;k<size&&k<4;k++)v|=uint32_t(p[i+k])<<(8*k);if(key==0x30210001)meas=v;if(key==0x30210002)nav=v;i+=size;}
  rateReadback=meas==100&&nav==1;
  if(rateReadback)configState="100 ms setting read back; check measured rate";
  logLine("# Rate readback measurement_ms="+String(meas)+" nav_ratio="+String(nav));
 }
 if(cls==1&&id==7){
  if(n==92&&captureData.active){size_t buffered=0;uart_get_buffered_data_len(GPS,&buffered);captureData.gnss(esp_timer_get_time(),p,(uint32_t)buffered);}
  gnss::Pvt sample;if(sample.decode(p,n)){
   if(pvtRate.observe(sample.tow,millis(),604800000)){pvt=sample;havePvt=true;
    // Measurement epoch spacing governs integration. Anchor the epoch clock to
    // receipt for coverage; browser polling never determines distance samples.
    uint32_t received=millis();
    motionValid=pvt.valid&&pvt.speed>=0&&pvt.sAcc<=2000;
    if(motionValid){smoothSpeed=smoother.update(pvt.north/1000.0,pvt.east/1000.0,pvt.sAcc/1000.0,pvt.tow);responsiveSpeed=responsive.update(pvt.north/1000.0,pvt.east/1000.0,pvt.tow);}
    else {smoother.reset();responsive.reset();}
    uint32_t interval=pvtRate.delta;
    if(lastMotion && (interval>300 || received-lastMotion>500))run.previous=false;
    run.sample(received,selectedSpeed(),motionValid,smoother.limited&&selectedMode=="smoothed",interval);
    flyRun.sample(received,interval,selectedSpeed(),pvt.sAcc/1000.0,motionValid);
    auto oldAccel=accelRun.state;
    double an=std::sqrt(motionSensor.accel[0]*motionSensor.accel[0]+motionSensor.accel[1]*motionSensor.accel[1]+motionSensor.accel[2]*motionSensor.accel[2]);
    double gn=std::sqrt(motionSensor.gyro[0]*motionSensor.gyro[0]+motionSensor.gyro[1]*motionSensor.gyro[1]+motionSensor.gyro[2]*motionSensor.gyro[2]);
    bool still=motionSensor.configured&&uint32_t(micros()-motionSensor.lastUs)<50000&&an>.9&&an<1.1&&gn<5;
    accelRun.sample(received,interval,pvt.north/1000.0,pvt.east/1000.0,pvt.sAcc/1000.0,motionValid,still);
    if(oldAccel!=accelRun.state&&accelRun.state==acceleration::Session::Running)captureData.event(esp_timer_get_time(),20,uint32_t(accelRun.launch*1000));
    if(oldAccel!=accelRun.state&&accelRun.state==acceleration::Session::Complete)captureData.event(esp_timer_get_time(),21,uint32_t(accelRun.finish*1000));
    lastMotion=received;
    logLine("# PVT,"+String(millis())+","+String(pvt.tow)+","+String(pvt.valid)+","+String(pvt.satellites)+","+String(pvt.speed)+","+String(pvt.sAcc)+","+String(pvt.north)+","+String(pvt.east)+","+String(pvt.down));}
  }
 }
}
void consume(const String &s){
 logLine(s);int star=s.indexOf('*');if(!s.startsWith("$")||star<1||star+3!=(int)s.length()){badLines++;return;}
 uint8_t sum=0;for(int i=1;i<star;i++)sum^=s[i];char *end;long expected=strtol(s.c_str()+star+1,&end,16);
 if(*end||end!=s.c_str()+s.length()||expected!=sum){badLines++;return;}
 validLines++;lastLine=millis();String body=s.substring(1,star),type=field(body,0);
 if(type.endsWith("GGA")){haveGga=true;lastGga=millis();ggaUtc=field(body,1);quality=field(body,6).toInt();satellites=field(body,7).toInt();hdop=number(field(body,8))?field(body,8).toFloat():0;}
 else if(type.endsWith("RMC")){haveRmc=true;lastRmc=millis();rmcUtc=field(body,1);rmcValid=field(body,2)=="A"&&number(field(body,7))&&field(body,7).toFloat()>=0;knots=rmcValid?field(body,7).toFloat():0;uint32_t ms;if(gnss::utcMillis(rmcUtc.c_str(),ms))nmeaRate.observe(ms,millis(),86400000);}
}
String statusJson(){
 uint32_t now=millis();const gnss::Rate& rate=havePvt?pvtRate:nmeaRate;
 bool fresh=havePvt?pvtRate.fresh(now):(validLines&&now-lastLine<1500);
 bool fix=havePvt?(fresh&&pvt.valid):(fresh&&haveGga&&now-lastGga<1500&&quality>=1&&quality<=5);
 bool speed=havePvt?(fix&&pvt.speed>=0):(fix&&haveRmc&&now-lastRmc<1500&&nmeaRate.fresh(now)&&rmcValid&&ggaUtc==rmcUtc);
 String j="{\"uptime\":"+String(now/1000)+",\"bytes\":"+String(bytesRx)+",\"valid\":"+String(validLines)+",\"bad\":"+String(badLines+decoder.bad);
 j+=",\"age\":"+(rate.seen?String(now-rate.arrival):String("null"));
 j+=",\"fix\":"+String(fix?"true":"false")+",\"fresh\":"+String(fresh?"true":"false");
 j+=",\"satellites\":"+(havePvt?(fresh?String(pvt.satellites):String("null")):((haveGga&&now-lastGga<1500)?String(satellites):String("null")));
 j+=",\"quality\":"+String(quality)+",\"hdop\":"+((fix&&haveGga&&now-lastGga<1500&&hdop>0)?String(hdop,2):String("null"));
 j+=",\"speedMps\":"+(speed?String(havePvt?pvt.speed/1000.0f:knots*0.514444f,3):String("null"));
 j+=",\"speedAccuracy\":"+((havePvt&&fix)?String(pvt.sAcc/1000.0f,3):String("null"));
 j+=",\"measuredHz\":"+((rate.fresh(now)&&rate.count>=3)?String(rate.hz(),2):String("null"));
 j+=",\"epochIntervalMs\":"+((rate.fresh(now)&&rate.delta)?String(rate.delta):String("null"));
 j+=",\"sampleSequence\":"+String(rate.sequence)+",\"epochMs\":"+(rate.seen?String(rate.epoch):String("null"));
 j+=",\"rateSource\":\""+String(havePvt?"UBX navigation epochs":"NMEA RMC epochs")+"\",\"requestedHz\":10,\"rateReadback\":"+String(rateReadback?"true":"false");
 bool usable=havePvt&&motionValid&&now-pvtRate.arrival<500;
 j+=",\"bootId\":\""+bootId+"\",\"mode\":\""+selectedMode+"\"";
 j+=",\"selectedSpeed\":"+(usable?String(selectedSpeed(),3):String("null"));
 j+=",\"smoothedSpeed\":"+(usable?String(smoothSpeed,3):String("null"));
 j+=",\"constrained\":"+String(usable&&selectedMode=="smoothed"&&smoother.limited?"true":"false");
 j+=",\"runMode\":\""+runMode+"\"";
 j+=",\"runActive\":"+String(run.active?"true":"false")+",\"runHasResult\":"+String(run.hasResult?"true":"false");
 j+=",\"elapsedMs\":"+String(run.elapsed(now))+",\"distanceM\":"+String(run.distance,3)+",\"coveredMs\":"+String(run.covered)+",\"missingMs\":"+String(run.missing(now))+",\"limitedSamples\":"+String(run.limited);
 j+=",\"flyStage\":"+String(flyRun.stage)+",\"flyPeak\":"+String(flyRun.peak,3);
 j+=",\"flyId\":"+String(flyRun.id)+",\"flyState\":\""+String(flyRun.name())+"\",\"flyLow\":"+String(flyRun.low,3)+",\"flyHigh\":"+String(flyRun.high,3)+",\"flyTarget\":"+String(flyRun.target,3)+",\"flyDistance\":"+String(flyRun.distance,3)+",\"flyZoneStart\":"+String(flyRun.zoneStart)+",\"flyFinish\":"+String(flyRun.finish)+",\"flyElapsed\":"+String(flyRun.state==fly::Session::Idle?0:flyRun.active()?now-flyRun.start:flyRun.finish);
 j+=",\"acceleration\":{\"state\":\""+String(accelRun.name())+"\",\"distance\":"+String(accelRun.distance,3)+",\"target\":"+String(accelRun.target,3)+",\"launch\":"+String(accelRun.launch,3)+",\"finish\":"+String(accelRun.finish,3)+"}";
 j+=",\"capture\":"+captureData.json();
 j+=",\"imu\":"+motionSensor.json();
 j+=",\"configuration\":\""+configState+"\",\"receiver\":\""+receiver+"\"}";
 return j;
}
void configurationTick(){
 uint32_t now=millis();
 if(!identified&&now>2000&&(!polls||now-lastPoll>=10000)){
  sendPacket(gnss::packet(0x0a,0x04,{}));lastPoll=now;polls++;
  if(polls>1)configState="No receiver reply; check green RX wire to ESP 17";
 }
 if(identified&&protocolMajor>=34&&!configSent){sendPacket(gnss::fastConfig());configSent=true;configAt=now;configState="10 Hz requested; awaiting acknowledgement";}
 if(configSent&&now-configAt>5000&&configState=="10 Hz requested; awaiting acknowledgement")configState="Configuration acknowledgement not received";
}

const char* startCapture(bool replace,bool bench,const String& notes){
 if(captureData.active||run.active||flyRun.active()||motionSensor.test.active())return "Stop the active test first.";
 if(!captureData.available())return "Recording memory unavailable; reconnect and check PSRAM.";
 if(!motionSensor.configured||!motionSensor.count||uint32_t(micros()-motionSensor.lastUs)>50000)return "Wait for fresh IMU readings.";
 if(!bench&&(!havePvt||!motionValid||millis()-lastMotion>=500||pvtRate.hz()<8))return "Wait outdoors for a usable GNSS fix at 10 Hz.";
 if(!captureData.begin(esp_timer_get_time(),replace,bench))return "Previous recording exists. Confirm replacement first.";
 captureWithFly=false;captureFlyDoneAt=0;accelRun=acceleration::Session();accelDoneAt=0;captureData.repKind="free";captureData.targetMetres=10;captureData.targetLow=6;captureData.targetHigh=7;captureData.setNotes(notes);
 if(!motionSensor.startRecording(captureData)){captureData.stop(esp_timer_get_time(),"FIFO configuration failed");return "Could not configure IMU buffering.";}
 return nullptr;
}
void stopCapture(){accelRun.stop();motionSensor.stopRecording();captureData.stop(esp_timer_get_time());if(captureWithFly&&flyRun.active())flyRun.stop(millis());captureWithFly=false;captureFlyDoneAt=0;}
void captureUsb(){
 // Explicit bench commands permit testing without changing the Mac's Wi-Fi network.
 static String command;
 while(Serial.available()){
  char c=Serial.read();if(c=='\r')continue;
  if(c=='\n'){
   if(command=="REC_BENCH"){const char* e=startCapture(true,true,"USB bench validation");Serial.println(e?e:"REC_STARTED");}
   else if(command=="REC_STOP"){stopCapture();Serial.println("REC_STOPPED");}
   else if(command=="REC_BINARY"&&!captureData.active&&captureData.hasData){Serial.setTxTimeoutMs(1000);Serial.println("REC_BIN_BEGIN");captureData.binary([](const char* part,size_t n){Serial.write((const uint8_t*)part,n);},bootId);Serial.println("REC_BIN_END");Serial.flush();Serial.setTxTimeoutMs(0);}
   else if(command=="REC_EXPORT"&&!captureData.active&&captureData.hasData){Serial.setTxTimeoutMs(1000);Serial.println("REC_CSV_BEGIN");captureData.csv([](const String& part){Serial.print(part);},bootId);Serial.println("REC_CSV_END");Serial.flush();Serial.setTxTimeoutMs(0);}
   else if(command=="REC_MARK"&&captureData.active){captureData.event(esp_timer_get_time(),10);Serial.println("REC_MARKED");}
   command="";
  }else if(command.length()<32)command+=c;else command="";
 }
}
void setup(){
 bootId=String(esp_random(),HEX);Serial.setTxBufferSize(4096);Serial.begin(115200);Serial.setTxTimeoutMs(0);rawLog.reserve(61000);
 uart_config_t c={};c.baud_rate=115200;c.data_bits=UART_DATA_8_BITS;c.parity=UART_PARITY_DISABLE;c.stop_bits=UART_STOP_BITS_1;c.flow_ctrl=UART_HW_FLOWCTRL_DISABLE;c.source_clk=UART_SCLK_DEFAULT;
 ESP_ERROR_CHECK(uart_param_config(GPS,&c));
 ESP_ERROR_CHECK(uart_set_pin(GPS,17,16,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE));
 ESP_ERROR_CHECK(uart_driver_install(GPS,16384,0,0,nullptr,0));
 captureData.allocate();
 motionSensor.begin();
 WiFi.mode(WIFI_AP);WiFi.softAP(WIFI_AP_SSID,WIFI_AP_PASSWORD,1,false,2);
 server.on("/",[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"text/html",PAGE);});
 server.on("/tradingview-5.0.8.js",[]{server.sendHeader("Content-Encoding","gzip");server.sendHeader("Cache-Control","public, max-age=604800, immutable");server.send_P(200,"application/javascript",(const char*)TRADINGVIEW_JS,sizeof(TRADINGVIEW_JS));});
 server.on("/workout-core.js",[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"application/javascript",WORKOUT_CORE);});
 server.on("/workout.js",[]{server.sendHeader("Cache-Control","no-store");server.send_P(200,"application/javascript",WORKOUT_APP);});
 server.on("/status",[]{server.sendHeader("Cache-Control","no-store");server.send(200,"application/json",statusJson());});
 server.on("/raw",[]{if(captureData.active){server.send(409,"text/plain","Raw preview paused during recording.");return;}server.sendHeader("Cache-Control","no-store");server.send(200,"text/plain",rawLog);});
 server.on("/download",[]{if(captureData.active){server.send(409,"text/plain","Stop recording before downloading.");return;}server.sendHeader("Content-Disposition","attachment; filename=NeedForSpeed-GPS.txt");server.send(200,"text/plain","# "+statusJson()+"\n# PVT columns: arrival_ms,iTOW_ms,fix_valid,satellites,speed_mm_s,sAcc_mm_s,north_mm_s,east_mm_s,down_mm_s\n"+rawLog);});
 server.on("/imu/zero",HTTP_POST,[]{
  if(captureData.active){server.send(409,"text/plain","Stop recording first.");return;}
  if(run.active||flyRun.active()){server.send(409,"text/plain","Stop the GNSS session first.");return;}
  if(!motionSensor.configured||!motionSensor.count||uint32_t(micros()-motionSensor.lastUs)>50000){server.send(409,"text/plain","Wait for a fresh IMU sample.");return;}
  motionSensor.test.zero(micros());server.send(200,"application/json",statusJson());
 });
 server.on("/imu/stop",HTTP_POST,[]{motionSensor.test.stop();server.send(200,"application/json",statusJson());});
 server.on("/mode",HTTP_POST,[]{
  if(run.active||flyRun.active()){server.send(409,"text/plain","Stop the timer before changing mode.");return;}
  String mode=server.arg("value");if(mode!="raw"&&mode!="smoothed"&&mode!="responsive"){server.send(400,"text/plain","Invalid mode");return;}
  selectedMode=mode;server.send(200,"application/json",statusJson());
 });
 server.on("/start",HTTP_POST,[]{
  if(captureData.active){server.send(409,"text/plain","Stop recording first.");return;}
  if(motionSensor.test.active()){server.send(409,"text/plain","Stop the IMU velocity test first.");return;}
  if(flyRun.active()){server.send(409,"text/plain","Stop the fly sprint first.");return;}
  if(!havePvt||!motionValid||millis()-lastMotion>=500){server.send(409,"text/plain","Wait for a fresh, usable GPS fix.");return;}
  if(!run.active){runMode=selectedMode;run.begin(millis());}server.send(200,"application/json",statusJson());
 });
 server.on("/stop",HTTP_POST,[]{if(run.active)run.end(millis());server.send(200,"application/json",statusJson());});

 server.on("/fly/start",HTTP_POST,[]{
  if(captureData.active){server.send(409,"text/plain","Stop recording first.");return;}
  if(motionSensor.test.active()){server.send(409,"text/plain","Stop the IMU velocity test first.");return;}
  if(run.active||flyRun.active()){server.send(409,"text/plain","Stop the active session first.");return;}
  if(!havePvt||!motionValid||millis()-lastMotion>=500){server.send(409,"text/plain","Wait for fresh usable GPS.");return;}
  String lo=server.arg("low"),hi=server.arg("high"),metres=server.arg("metres"),peak=server.arg("peak");
  if(peak.length()&&(!number(peak)||peak.toDouble()<=lo.toDouble()||peak.toDouble()>30)){server.send(400,"text/plain","Estimated top speed must exceed the minimum and be at most 30 m/s.");return;}
  if(!number(lo)||!number(hi)||!number(metres)||lo.toDouble()<.5||hi.toDouble()<lo.toDouble()||hi.toDouble()>20||metres.toDouble()<5||metres.toDouble()>1000){server.send(400,"text/plain","Use speeds 0.5–20 m/s, maximum >= minimum, and distance 5–1000 m.");return;}
  const char* e=startCapture(server.arg("replace")=="1",false,"Live fly sprint with raw IMU + GNSS");
  if(e){server.send(409,"text/plain",e);return;}
  if(!flyRun.begin(millis(),lo.toDouble(),hi.toDouble(),metres.toDouble(),peak.length()?peak.toDouble():0)){stopCapture();server.send(409,"text/plain","Could not start fly sprint.");return;}
  captureData.repKind="fly";captureData.targetMetres=metres.toDouble();captureData.targetLow=lo.toDouble();captureData.targetHigh=hi.toDouble();captureWithFly=true;
  server.send(200,"application/json",statusJson());
 });
 server.on("/fly/stop",HTTP_POST,[]{flyRun.stop(millis());if(captureWithFly)stopCapture();server.send(200,"application/json",statusJson());});
 server.on("/fly/trace",[]{if(captureData.active){server.send(409,"text/plain","Trace preview paused during recording.");return;}
  server.sendHeader("Cache-Control","no-store");
  String j="{\"bootId\":\""+bootId+"\",\"id\":"+String(flyRun.id)+",\"points\":[";j.reserve(flyRun.count*24+100);
  for(unsigned i=0;i<flyRun.count;i++){if(i)j+=",";j+="["+String(flyRun.points[i].ms)+","+(isfinite(flyRun.points[i].speed)?String(flyRun.points[i].speed,3):String("null"))+"]";}
  j+="]}";server.send(200,"application/json",j);
 });
 server.on("/fly/download",[]{if(captureData.active){server.send(409,"text/plain","Stop recording first.");return;}
  server.sendHeader("Content-Disposition","attachment; filename=fly-sprint.csv");
  String csv="# "+statusJson()+"\ntime_s,speed_mps\n";csv.reserve(flyRun.count*24+2000);
  for(unsigned i=0;i<flyRun.count;i++)csv+=String(flyRun.points[i].ms/1000.0,3)+","+(isfinite(flyRun.points[i].speed)?String(flyRun.points[i].speed,3):String(""))+"\n";
  server.send(200,"text/csv",csv);
 });

 server.on("/capture/start",HTTP_POST,[]{
  String kind=server.arg("kind");if(!kind.length())kind="free";
  if(kind=="fly"){server.send(400,"text/plain","Refresh the page and start Fly sprint from Workout reps so recording and beeps start together.");return;}
  double metres=server.hasArg("metres")?server.arg("metres").toDouble():10,lo=6,hi=7;
  if((kind!="free"&&kind!="acceleration"&&kind!="fly")||!isfinite(metres)||metres<1||metres>1000){server.send(400,"text/plain","Choose a valid rep, distance 1–1000 m, and speed zone 0.5–20 m/s.");return;}
  if((server.hasArg("metres")&&!number(server.arg("metres")))){server.send(400,"text/plain","Rep settings must be numbers.");return;}
  const char* e=startCapture(server.arg("replace")=="1",server.arg("indoor")=="1",server.arg("notes"));
  if(e){server.send(409,"text/plain",e);return;}
  captureData.repKind=kind;captureData.targetMetres=metres;if(kind=="acceleration")accelRun.begin(millis(),metres);captureData.targetLow=lo;captureData.targetHigh=hi;
  server.send(200,"application/json",statusJson());
 });
 server.on("/capture/stop",HTTP_POST,[]{stopCapture();server.send(200,"application/json",statusJson());});
 server.on("/capture/mark",HTTP_POST,[]{
  String v=server.arg("code");int code=v.toInt();if(!captureData.active||!number(v)||code<3||code>10||v!=String(code)){server.send(400,"text/plain","Choose an activity while recording.");return;}
  captureData.event(esp_timer_get_time(),code);server.send(200,"application/json",statusJson());
 });
 server.on("/capture/binary",[]{
  if(captureData.active||!captureData.hasData){server.send(409,"text/plain","Stop a recording before saving.");return;}
  server.sendHeader("Cache-Control","no-store");server.sendHeader("Content-Disposition","attachment; filename=NeedForSpeed-"+bootId+"-"+String(captureData.id)+".nfs");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"application/octet-stream","");
  captureData.binary([](const char* part,size_t n){server.sendContent(part,n);},bootId);server.sendContent("");
 });
 server.on("/capture/download",[]{
  if(captureData.active||!captureData.hasData){server.send(409,"text/plain","Stop a recording before downloading.");return;}
  server.sendHeader("Cache-Control","no-store");server.sendHeader("Content-Disposition","attachment; filename=NeedForSpeed-session-"+bootId+"-"+String(captureData.id)+".csv");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"text/csv","");
  captureData.csv([](const String& part){server.sendContent(part);},bootId);server.sendContent("");
 });
 server.begin();
}
void loop(){
 uint8_t data[1024];int n=uart_read_bytes(GPS,data,sizeof(data),0);
 for(int i=0;i<n;i++){bytesRx++;decoder.feed(data[i],millis(),[](const std::string& s){consume(String(s.c_str()));},binaryMessage);}
 captureData.tick(esp_timer_get_time());captureUsb();motionSensor.tick();configurationTick();flyRun.tick(millis());server.handleClient();motionSensor.tick();
 accelRun.tick(millis());
 if(captureData.active&&captureData.repKind=="acceleration"&&!accelRun.active()){
  if(!accelDoneAt)accelDoneAt=millis();
  if(accelRun.state!=acceleration::Session::Complete||millis()-accelDoneAt>=2000)stopCapture();
 }
 if(captureWithFly){
  if(!captureData.active){if(flyRun.active())flyRun.stop(millis());captureWithFly=false;}
  else if(!flyRun.active()){if(!captureFlyDoneAt)captureFlyDoneAt=millis();if(flyRun.state!=fly::Session::Complete||millis()-captureFlyDoneAt>=2000)stopCapture();}
 }
 static uint32_t last=0;
 if(millis()-last>=2000){last=millis();if(Serial){String status=statusJson();if(Serial.availableForWrite()>=(int)status.length()+2)Serial.println(status);}}
 delay(1);
}
