#include "nexus_apps.h"
#include "nexus_spectrum.h"
#include "nexus_bridge.h"
#include "nexus_runtime.h"
#include "core/display.h"
#include "core/led_control.h"
#include "core/mykeyboard.h"
#include "core/scrollableTextArea.h"
#include "core/utils.h"
#include "core/settings.h"
#include "modules/others/mic.h"
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <cmath>
#include <ctime>
#include <cstdlib>

namespace {
std::atomic<uint32_t> soundUntil{0};
std::atomic<bool> soundPending{false};
bool soundWarning=true;
int soundThreshold=25;
bool soundLoaded=false;
void show(const char *title,const String &body) {
    ScrollableTextArea view(title);
    view.fromString(body);
    view.show(true);
}
void info(const char *name,const char *body) { show(name,String(body)); }
void loadSound() {
    if(soundLoaded) return;
    Preferences p;
    if(p.begin("nexus",true)){
        soundWarning=p.getBool("snd_warn",true);
        soundThreshold=p.getInt("snd_pct",25);
        p.end();
    }
    if(soundThreshold<5||soundThreshold>80) soundThreshold=25;
    soundLoaded=true;
}
void saveSound(){
    Preferences p;
    if(p.begin("nexus",false)){
        p.putBool("snd_warn",soundWarning);
        p.putInt("snd_pct",soundThreshold);
        p.end();
    }
}
String status(){
    int b=getBattery();
    String s="NEXUS OS 0.5\nBattery: ";
    s+=b>0?String(b)+"%":"unavailable";
    s+="\nFree heap: "+String(ESP.getFreeHeap()/1024)+" KiB";
    s+="\nCPU: "+String(ESP.getCpuFreqMHz())+" MHz";
    s+="\nWiFi: ";
    s+=WiFi.status()==WL_CONNECTED?"connected":"offline";
    s+="\nAI: ";
    s+=nexusAiReady()?"backend ready":"provider required";
    return s;
}
const char *actionName(NexusAction a){
    switch(a){
        case NexusAction::Status:return "System status";
        case NexusAction::Blue:return "Blue LED";
        case NexusAction::Cyan:return "Cyan LED";
        case NexusAction::Dim:return "Dim screen";
        case NexusAction::Normal:return "Normal screen";
    }
    return "Unknown";
}
void action(NexusAction a){
    String result;
    nexusExecuteLocalAction(a,result);
    show("NEXUS ACTION",result);
}
void pickAction(const char *title){
    std::vector<Option> v;
    for(int i=0;i<5;i++){
        NexusAction a=static_cast<NexusAction>(i);
        v.emplace_back(String(actionName(a)),[a](){action(a);});
    }
    v.emplace_back("Back",[](){});
    loopOptions(v,MENU_TYPE_SUBMENU,title);
}
String protocol(){
    Preferences p;
    if(!p.begin("nexus",true))return "";
    String value=p.getString("protocol","");
    p.end();
    return value;
}
bool writeProtocol(const String &value){
    Preferences p;
    if(!p.begin("nexus",false))return false;
    bool ok=value.isEmpty()?(p.remove("protocol")||!p.isKey("protocol")):p.putString("protocol",value)>0;
    p.end();return ok;
}
void addStep(){
    String old=protocol();
    if(old.length()>=6){displayWarning("Maximum 6 steps",true);return;}
    std::vector<Option> v;
    for(int i=0;i<5;i++){
        v.emplace_back(String(actionName(static_cast<NexusAction>(i))),[old,i](){
            String next=old+String(i);
            displayTextLine(writeProtocol(next)?"Step saved":"Save failed",true);
        });
    }
    v.emplace_back("Back",[](){});
    loopOptions(v,MENU_TYPE_SUBMENU,"Add function step");
}
void viewProtocol(){
    String p=protocol(),s="";
    for(unsigned i=0;i<p.length();i++){
        if(p[i]<'0'||p[i]>'4')continue;
        s+=String(i+1)+". "+actionName(static_cast<NexusAction>(p[i]-'0'))+"\n";
    }
    show("MY PROTOCOL",s.isEmpty()?"No steps yet":s);
}
void runProtocol(){
    String p=protocol();
    if(p.isEmpty()){displayWarning("Create a protocol first",true);return;}
    String report="";
    for(unsigned i=0;i<p.length()&&i<6;i++){
        if(p[i]<'0'||p[i]>'4')continue;
        String result;
        NexusAction a=static_cast<NexusAction>(p[i]-'0');
        bool ok=nexusExecuteLocalAction(a,result);
        report+=String(actionName(a))+": "+(ok?"OK":"Unavailable")+"\n";
        delay(25);
    }
    show("PROTOCOL RESULT",report);
}
void moon(){
    time_t now=time(nullptr);
    if(now<1700000000){info("PLANETARY","Set clock before using astronomy tools.");return;}
    // Mean synodic period; approximation, not an ephemeris.
    double age=fmod((double(now)-947182440.0)/86400.0,29.530588853);
    if(age<0)age+=29.530588853;
    double light=50.0*(1.0-cos(2.0*PI*age/29.530588853));
    String s="Approximate lunar phase\nAge: "+String(age,1)+" days\nIllumination: "+String(light,0)+"%\n";
    s+=age<14.7653?"Waxing":"Waning";
    s+="\nMean orbit model only. No live satellite or planet positions.";
    show("PLANETARY",s);
}
void knowledge(){
    std::vector<Option> v={
        {"Physics",[](){info("PHYSICS","v = d/t\nF = m*a\nEc = m*v^2/2\nP = U*I\nE = P*t\nSI units");}},
        {"Maths",[](){info("MATHS","(exp x)' = exp x\n(ln x)' = 1/x\n(a*x+b)' = a\nDelta = b^2-4ac\nDot product: ax*bx+ay*by");}},
        {"Astronomy",[](){info("ASTRONOMY","c = 299792458 m/s\n1 AU = 149597870700 m\n1 light-year ~ 9.46e15 m\nMean lunar period: 29.53 days");}},
        {"Back",[](){}}
    };
    loopOptions(v,MENU_TYPE_SUBMENU,"KNOWLEDGE CORE");
}
}
bool nexusSoundAlertActive(){
    if(!soundPending.load())return false;
    if(static_cast<int32_t>(soundUntil.load()-millis())>0)return true;
    soundPending.store(false);return false;
}
bool nexusExecuteLocalAction(NexusAction a,String &result){
    if(nexusIsLocked()){result="Locked";return false;}
    switch(a){
        case NexusAction::Status:result=status();return true;
        case NexusAction::Blue:
        case NexusAction::Cyan:
#ifdef HAS_RGB_LED
            bruceConfig.setLedColor(a==NexusAction::Blue?0x008CFF:0x00E8FF);
            bruceConfig.setLedEffect(LED_COLOR_BREATHE);
            ledSetup();result="LED updated";return true;
#else
            result="RGB unavailable";return false;
#endif
        case NexusAction::Dim:setBrightness(20,false);result="Screen dimmed";return true;
        case NexusAction::Normal:setBrightness(bruceConfig.bright,false);result="Brightness restored";return true;
    }
    result="Action not supported";return false;
}
void nexusActionMenu(){pickAction("AI ACTION ENGINE");}
void nexusLocalCommandMenu(){
    String cmd=keyboard("",40,"status / blue / cyan / dim / normal");
    cmd.trim();cmd.toLowerCase();
    if(cmd=="status"||cmd=="battery")action(NexusAction::Status);
    else if(cmd=="blue")action(NexusAction::Blue);
    else if(cmd=="cyan")action(NexusAction::Cyan);
    else if(cmd=="dim")action(NexusAction::Dim);
    else if(cmd=="normal")action(NexusAction::Normal);
    else if(!cmd.isEmpty()&&cmd[0]!=27)displayWarning("Unknown local command",true);
}
void nexusDashboard() {
    check(SelPress);
    check(EscPress);
    uint32_t last = 0;
    bool detail = false, redraw = true;
    int b = 0;
    const uint16_t bg = 0x0862;
    while (true) {
        if (check(EscPress)) return;
        if (check(SelPress)) {
            nexusActionMenu();
            redraw = true;
        }
        if (check(NextPress) || check(PrevPress)) {
            detail = !detail;
            redraw = true;
        }
        if (redraw || millis() - last >= 1000) {
            last = millis();
            if (redraw) tft.fillScreen(bg);
            redraw = false;
            b = getBattery();
            uint16_t accent = b > 0 && b < nexusBatteryThreshold() ? 0xFCA0 : (detail ? 0xB55F : 0x6FBA);
            tft.setTextColor(accent, bg);
            tft.setTextSize(1);
            tft.fillRect(0, 0, tftWidth, 18, bg);
            tft.drawCentreString(
                detail ? "NEXUS   /   TELEMETRY" : "NEXUS   /   LIVING OS", tftWidth / 2, 6, 1
            );
            tft.drawLine(8, 20, tftWidth - 8, 20, accent);
            time_t now = time(nullptr);
            struct tm tmv{};
            localtime_r(&now, &tmv);
            char clock[12];
            strftime(clock, sizeof(clock), "%H:%M:%S", &tmv);
            tft.setTextSize(3);
            tft.drawCentreString(clock, tftWidth / 2, 32, 1);
            tft.setTextSize(1);
            tft.fillRect(0, 68, tftWidth, 65, bg);
            tft.drawCentreString(b > 0 ? String("ENERGY ") + b + "%" : "ENERGY --", tftWidth / 2, 71, 1);
            int bw = tftWidth - 40;
            tft.drawRect(20, 86, bw, 8, 0x34C9);
            if (b > 0) tft.fillRect(21, 87, (bw - 2) * min(b, 100) / 100, 6, accent);
            String link =
                WiFi.isConnected() ? String("WIFI  ") + WiFi.localIP().toString() : String("WIFI OFFLINE");
            String ai = nexusBridgeBusy() ? "AI BUSY"
                        : nexusAiReady()  ? "AI PAIRING LOADED"
                                          : "AI NOT CONFIGURED";
            tft.drawCentreString(
                detail ? String("FREE HEAP  ") + ESP.getFreeHeap() / 1024 + " KiB" : link,
                tftWidth / 2,
                103,
                1
            );
            tft.drawCentreString(
                detail ? String("CPU  ") + ESP.getCpuFreqMHz() + " MHz" : ai, tftWidth / 2, 118, 1
            );
            tft.drawCentreString("Dial: view   Click: actions   Back: exit", tftWidth / 2, tftHeight - 12, 1);
        }
        delay(35);
    }
}
void nexusSoundSettings(){
    loadSound();
    while(true){
        std::vector<Option> v={
            {String("Red alert: ")+(soundWarning?"ON":"OFF"),[](){soundWarning=!soundWarning;saveSound();}},
            {"Sensitive: 10% FS",[](){soundThreshold=10;saveSound();}},
            {"Normal: 25% FS",[](){soundThreshold=25;saveSound();}},
            {"High: 50% FS",[](){soundThreshold=50;saveSound();}},
            {"Back",[](){}}
        };
        int i=loopOptions(v,MENU_TYPE_SUBMENU,"Sound threshold");
        if(i<0||i==4)return;
    }
}
void nexusSoundMenu(){
    loadSound();
    bool consent=false;
    std::vector<Option> v={{"Cancel",[](){}},{"Start local mic",[&consent](){consent=true;}}};
    loopOptions(v,MENU_TYPE_SUBMENU,"No recording / no upload");
    if(!consent)return;
    displayTextLine("MIC ACTIVE / local only",false);
    check(SelPress);check(EscPress);
    uint32_t lastAlert=0;
    while(true){
        if(check(EscPress)||check(SelPress))break;
        int16_t *samples=nullptr;uint32_t rate=0;
        if(!mic_capture_samples(512,16000,1.0f,&samples,&rate)||!samples){
            free(samples);displayError("Mic busy or unavailable",true);break;
        }
        double mean=0,energy=0;
        for(int i=0;i<512;i++)mean+=samples[i];
        mean/=512;
        for(int i=0;i<512;i++){double x=samples[i]-mean;energy+=x*x;}
        float bands[16]={};
        if(rate==16000)for(int i=0;i<16;i++)bands[i]=NexusAudio::amplitude(samples,mean,i);
        free(samples);
        double rms=sqrt(energy/512);
        int level=min(100,(int)(100*rms/32768.0));
        bool loud=level>=soundThreshold;
        if(loud&&soundWarning&&(!lastAlert||millis()-lastAlert>3000)){
            lastAlert=millis();soundUntil.store(millis()+2500);soundPending.store(true);
#ifdef HAS_RGB_LED
            ledSetup();
#endif
        }
        tft.fillScreen(0x0862);tft.setTextSize(1);tft.setTextColor(loud?TFT_RED:0x6FBA,0x0862);
        tft.drawCentreString("MIC ACTIVE / SOUND MONITOR",tftWidth/2,10,1);
        tft.setTextSize(3);tft.drawCentreString(String(level)+"%",tftWidth/2,39,1);
        int bw=tftWidth-30;
        tft.drawRect(15,76,bw,14,TFT_WHITE);
        tft.fillRect(16,77,(bw-2)*level/100,12,loud?TFT_RED:0x6FBA);
        tft.setTextSize(1);tft.drawCentreString(String("Threshold ")+soundThreshold+"% FS",tftWidth/2,102,1);
        tft.drawCentreString("Relative FS / 250 - 4000 Hz",tftWidth/2,114,1);
        if(tftHeight>=165 && rate==16000){
            for(int i=0;i<16;i++){
                int height=min(26,int(26*sqrtf(bands[i])));
                if(height)tft.fillRect(15+i*bw/16,152-height,bw/16-2,height,0x6FBA);
            }
        }
        tft.drawCentreString("Click / Back: stop mic",tftWidth/2,tftHeight-12,1);
        delay(180);
    }
    soundPending.store(false);
#ifdef HAS_RGB_LED
    ledSetup();
#endif
}
void nexusControlMenu(){
    std::vector<Option> v={
        {"Device control",[](){pickAction("DEVICE CONTROL");}},
        {"Phone link (unavailable)",[](){info("PHONE LINK","Companion iPhone app required. No pairing or remote access implemented.");}},
        {"Computer link (unavailable)",[](){info("COMPUTER LINK","Mac companion service required. No shell or arbitrary command execution.");}},
        {"Nexus link (unavailable)",[](){info("NEXUS LINK","Reserved for future owner-paired ESP32 modules. No radio service started.");}},
        {"Digital twin",[](){show("DIGITAL TWIN / LOCAL",status()+"\nExternal devices: not connected");}},
        {"Back",[](){}}
    };
    loopOptions(v,MENU_TYPE_SUBMENU,"CONTROL & LINKS");
}
void nexusProtocolMenu(){
    std::vector<Option> v={
        {"Function creator: add step",addStep},
        {"View saved protocol",viewProtocol},
        {"Run protocol",runProtocol},
        {"Clear protocol",[](){std::vector<Option> c={{"Confirm clear",[](){writeProtocol("");}},{"Cancel",[](){}}};loopOptions(c,MENU_TYPE_SUBMENU,"Clear protocol?");}},
        {"Back",[](){}}
    };
    loopOptions(v,MENU_TYPE_SUBMENU,"PROTOCOL ENGINE");
}
void nexusScienceMenu(){
    std::vector<Option> v={
        {"Knowledge core",knowledge},
        {"Planetary intelligence",moon},
        {"Universal translator",nexusTranslate},
        {"Back",[](){}}
    };
    loopOptions(v,MENU_TYPE_SUBMENU,"SCIENCE & KNOWLEDGE");
}
void nexusUpdateMenu(){
    show("UPDATE CENTER","NEXUS 0.5 source prototype\nChannel: nexus-v0.5\nBuild with GitHub Actions.\nOTA unavailable. Factory partition only. No OTA slots or rollback.");
}
