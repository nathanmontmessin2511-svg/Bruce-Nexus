"""Render the embedded coreFrame function against our offline TFT mock."""
import subprocess
from pathlib import Path
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "src/core/nexus_voice.cpp").read_text()
draw = src[src.index("void coreFrame("):src.index("bool progressVoice(")]
mock = r"""
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include "nexus_panel.h"
struct Display: Panel {
    using Panel::drawString;
    void drawString(std::string s,int x,int y,int f){ Panel::drawString(s.c_str(),x,y,f); }
    void fillSprite(int c){fillScreen(c);}
    void drawFastHLine(int x,int y,int n,int c){fillRect(x,y,n,1,c);}
    void pushSprite(int,int){}
} panel, *screen=&panel;
std::string String(float f,int){char s[32]; snprintf(s,32,"%.1f",f);return s;}
int tick;
int millis(){return tick*100;}
bool listening;
size_t total=96000;
"""
main = """
int main(int argc,char**argv){
    assert(argc==2);
    for(tick=0;tick<60;tick++){
        int amplitude=20+int(215*fabs(sin(tick*.43)*cos(tick*.21)));
        for(int p=0;p<2;p++){
            listening=p==0;
            coreFrame(amplitude,(tick+1)*1600);
            panel.save(argv[1],p,tick);
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    cpp = path / "render.cpp"
    cpp.write_text(mock + draw + main)
    subprocess.run(["g++", "-std=c++17", "-I", root/"tests", "-O2", cpp, "-o", path/"render"], check=True)
    subprocess.run([path/"render", path], check=True)
    filters = ("[0][1]hstack,split[a][b];[a]palettegen=max_colors=32[p];"
               "[b][p]paletteuse=dither=none:diff_mode=rectangle")
    subprocess.run(["ffmpeg","-v","error","-y","-framerate","10","-i",path/"0_%03d.ppm",
                    "-framerate","10","-i",path/"1_%03d.ppm","-filter_complex",filters,
                    "-loop","0",root/"docs/nexus/voice.gif"],check=True)
