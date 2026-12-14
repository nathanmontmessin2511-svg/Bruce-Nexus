"""Execute the firmware's LED loop on a host with a simulated clock and pixel sink."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1] / "src/core"
code = (root / "led_control.cpp").read_text()
defines = (root / "led_control.h").read_text()
mock = r"""
#include "nexus_rgb.h"
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
using std::min;
using std::max;
#define PI 3.14159265359
#define LED_COUNT 8
#define HAS_ENCODER_LED
#define portMUX_TYPE int
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m)
#define portEXIT_CRITICAL(m)
#define pdMS_TO_TICKS(t) t
struct CRGB {
    enum Named {Black=0,Red=0xff0000};
    union {uint8_t r,red;};
    union {uint8_t g,green;};
    union {uint8_t b,blue;};
    CRGB(uint32_t c=0):r(c>>16),g(c>>8),b(c){}
    CRGB(int x,int y,int z):r(x),g(y),b(z){}
    void nscale8_video(int v){r=r*v/255;g=g*v/255;b=b*v/255;}
    int packed()const{return r*65536+g*256+b;}
};
void fill_solid(CRGB* p,int n,CRGB c){std::fill(p,p+n,c);}
int random(int lo,int hi){return (lo+hi)/2;}
struct {
    uint32_t ledColor=0x9c36ff;
    int ledEffect=0,ledEffectSpeed=11,ledEffectDirection=1,ledBright=50,ledEnabled=1;
} bruceConfig;
std::atomic<int> EncoderLedChange{0};
unsigned step;
uint32_t millis(){return step*50;}
bool nexusIsLocked(){return step<6;}
bool nexusSoundAlertActive(){return step>=30&&step<42;}
bool nexusBatteryEnabled(){return true;}
int getBattery(){return 80;}
int nexusBatteryThreshold(){return 35;}
enum class NexusAiState {Idle,Listening,Thinking,Speaking,Reply};
NexusAiState nexusLedAiState(){return step==44?NexusAiState::Reply:NexusAiState::Idle;}
bool nexusAiBluePalette(){return false;}
bool nexusAiLedEnabled(){return true;}
struct Sink {void setBrightness(int){} void show();} FastLED;
void vTaskDelay(int);
"""
checks = r"""
CRGB saved[8];
void Sink::show(){
    for(auto px:leds){
        if(!bruceConfig.ledEnabled||!bruceConfig.ledBright){assert(px.packed()==0);continue;}
        if(step<6)assert(px.packed()==0xff0000);
        if(step>=6&&step<26)assert(px.packed()==0x008cff);
        if(step==26&&bruceConfig.ledEffect==LED_EFFECT_COLOR_CYCLE)assert(px.b>px.r);
    }
    if(step==43 && bruceConfig.ledEnabled && bruceConfig.ledBright){
        for(int i=0;i<8;i++)assert(leds[i].packed()==(i<3?0x10e4ff:0));
    }
    if(step==29)std::copy(leds,leds+8,saved);
    if(step==42||step==45)assert(memcmp(saved,leds,sizeof(saved))==0);
}
void vTaskDelay(int ms){
    assert(ms==50);
    if(++step==6)accepted.store(true);
    if(step==43)nexusLabLights(0x10e4ff,3);
    if(step==45)nexusLabLights(0,0);
    if(step==46)throw 1;
}
int main(){
    for(int state=0;state<3;state++)for(int dir:{-1,1})for(int effect=0;effect<10;effect++){
        bruceConfig.ledEnabled=state!=0;
        bruceConfig.ledBright=state==1?0:50;
        bruceConfig.ledEffectDirection=dir;
        bruceConfig.ledEffect=effect;
        publishProfile();
        step=0;
        try{ledEffectTask(nullptr);}catch(int){}
        assert(step==46);
    }
    puts("60 scenarios / 2760 rendered frames: PASS");
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "frames.cpp"
    path.write_text(mock + defines[defines.index("#define LED_EFFECT_SOLID"):defines.index("CRGB hsvToRgb")]
                    + code[code.index("CRGB leds["):code.index("void beginLed()")] + checks)
    binary = Path(tmp) / "frames"
    subprocess.run(["g++", "-std=c++17", "-fsanitize=undefined", "-fno-sanitize-recover=all",
                    "-I", root, path, "-o", binary], check=True)
    subprocess.run([binary], check=True)
