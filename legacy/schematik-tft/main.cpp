#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <time.h>
Adafruit_ILI9341 tft(27,26,25);
WebServer server(80);
Preferences prefs;
String ssid, pass, zone, admin, lastFrame;
int theme=0, rotation=1; bool hours=false;
String escape(String s){s.replace("&","&amp;");s.replace("\"","&quot;");s.replace("<","&lt;");s.replace(">","&gt;");return s;}
bool authorized(){if(server.authenticate("admin",admin.c_str())) return true; server.requestAuthentication();return false;}
void timezoneApply(){setenv("TZ",zone.c_str(),1);tzset();}
void page(){
 if(!authorized())return;
 String h=R"(<html><head><meta name="viewport" content="width=device-width"><title>Christmas countdown</title></head><body style="font-family:sans-serif;max-width:650px;margin:30px auto;padding:15px"><h1>Christmas countdown</h1><form method="post" action="/save">)";
 h+="<p>Wi-Fi name <input name='ssid' maxlength='32' value=\""+escape(ssid)+"\"></p><p>Wi-Fi password <input type='password' name='pass' placeholder='Leave blank to keep'></p>";
 h+="<p>Timezone <select name='zone'>";
 const char* labels[]={"UTC","London","Paris / Berlin","New York","Chicago","Denver","Los Angeles","India","Tokyo","Sydney"};
 const char* zones[]={"UTC0","GMT0BST,M3.5.0/1,M10.5.0","CET-1CEST,M3.5.0,M10.5.0/3","EST5EDT,M3.2.0,M11.1.0","CST6CDT,M3.2.0,M11.1.0","MST7MDT,M3.2.0,M11.1.0","PST8PDT,M3.2.0,M11.1.0","IST-5:30","JST-9","AEST-10AEDT,M10.1.0,M4.1.0/3"};
 for(int i=0;i<10;i++)h+="<option value=\""+String(zones[i])+"\""+(zone==zones[i]?" selected":"")+">"+labels[i]+"</option>";
 h+="</select></p><p>Custom timezone rule (optional) <input name='custom' maxlength='100'></p><p>Custom rules use POSIX timezone notation, e.g. MST7 for Arizona.</p>";
 h+="<p>Colours <select name='theme'><option value='0'"+String(theme==0?" selected":"")+">Festive green</option><option value='1'"+String(theme==1?" selected":"")+">Red</option><option value='2'"+String(theme==2?" selected":"")+">Dark</option></select></p>";
 h+="<p>Orientation <select name='rotation'>";for(int i=0;i<4;i++)h+="<option value='"+String(i)+"'"+(rotation==i?" selected":"")+">"+String(i*90)+" degrees</option>";h+="</select></p>";
 h+="<p><label><input type='checkbox' name='hours'"+String(hours?" checked":"")+">Show hours and minutes</label></p><p>New admin password (at least 8 characters) <input type='password' name='admin'></p><button>Save and restart</button></form><p>Login user: admin. The setup hotspot remains available for recovery. No cloud account required.</p></body></html>";
 server.send(200,"text/html",h);
}
void save(){
 if(!authorized())return;
 String s=server.arg("ssid"), z=server.arg("custom"); if(z.length()==0)z=server.arg("zone");
 String a=server.arg("admin");
 if(s.length()>32 || z.length()==0 || z.length()>100 || (a.length()>0 && a.length()<8)){server.send(400,"text/plain","Invalid settings: admin password needs at least 8 characters.");return;}
 prefs.putString("ssid",s);if(server.arg("pass").length())prefs.putString("pass",server.arg("pass"));prefs.putString("zone",z);
 prefs.putInt("theme",constrain(server.arg("theme").toInt(),0,2));prefs.putInt("rot",constrain(server.arg("rotation").toInt(),0,3));prefs.putBool("hours",server.hasArg("hours"));if(a.length())prefs.putString("admin",a);
 server.send(200,"text/html","Saved. Restarting. Reconnect and reload this page.");delay(500);ESP.restart();
}
void line(String s,int y,int size,uint16_t color){tft.setTextSize(size);tft.setTextColor(color);tft.setCursor(max(0,(tft.width()-int(s.length())*6*size)/2),y);tft.print(s);}
long calendarDay(struct tm d){
 int y=d.tm_year+1900; unsigned m=d.tm_mon+1; y-=m<=2; int era=y/400; unsigned yo=y-era*400; unsigned doy=(153*(m+(m>2?-3:9))+2)/5+d.tm_mday-1; return era*146097L+yo*365+yo/4-yo/100+doy;
}
void render(){
 time_t now=time(nullptr); struct tm local;localtime_r(&now,&local);
 String big, detail;
 if(now<1700000000){big="Set up Wi-Fi";detail="Waiting for internet time";}
 else if(local.tm_mon==11 && local.tm_mday==25){big="Merry";detail="Christmas!";}
 else{
 struct tm target={};target.tm_year=local.tm_year;target.tm_mon=11;target.tm_mday=25;target.tm_isdst=-1;
 time_t end=mktime(&target);if(now>=end){target.tm_year++;target.tm_isdst=-1;end=mktime(&target);}
 long seconds=long(difftime(end,now));
 // Calendar days use UTC date representations, avoiding daylight-saving day lengths.
 struct tm date=local;date.tm_hour=0;date.tm_min=0;date.tm_sec=0;
 long days=calendarDay(target)-calendarDay(date);
 big=String(days)+" days";
 detail=hours?String(seconds/86400)+"d "+String((seconds/3600)%24)+"h "+String((seconds/60)%60)+"m left":"until Christmas";
 }
 String ip=WiFi.status()==WL_CONNECTED?WiFi.localIP().toString():"192.168.4.1";
 String frame=big+detail+ip+String(theme)+String(rotation);
 if(frame==lastFrame)return;lastFrame=frame;
 uint16_t bg=theme==0?0x0200:theme==1?0x7800:ILI9341_BLACK;
 tft.fillScreen(bg);line("CHRISTMAS COUNTDOWN",15,2,ILI9341_WHITE);line(big,70,big.length()>10?2:4,ILI9341_WHITE);line(detail,125,2,ILI9341_YELLOW);
 line("Admin: "+ip,tft.height()-42,1,ILI9341_WHITE);line("Setup Wi-Fi: Christmas-Setup",tft.height()-24,1,ILI9341_WHITE);
}
void setup(){
 Serial.begin(115200);pinMode(33,OUTPUT);digitalWrite(33,HIGH);
 SPI.begin(18,19,23);tft.begin();
 prefs.begin("christmas",false);ssid=prefs.getString("ssid","");pass=prefs.getString("pass","");zone=prefs.getString("zone","UTC0");admin=prefs.getString("admin","Christmas2026!");theme=prefs.getInt("theme",0);rotation=prefs.getInt("rot",1);hours=prefs.getBool("hours",false);tft.setRotation(rotation);
 WiFi.mode(WIFI_AP_STA);WiFi.softAP("Christmas-Setup","Christmas2026!");if(ssid.length())WiFi.begin(ssid.c_str(),pass.c_str());WiFi.setAutoReconnect(true);
 configTime(0,0,"pool.ntp.org","time.nist.gov");timezoneApply();
 server.on("/",HTTP_GET,page);server.on("/save",HTTP_POST,save);server.begin();render();
}
void loop(){server.handleClient();static uint32_t last=0;if(millis()-last>=1000){last=millis();render();}delay(2);}