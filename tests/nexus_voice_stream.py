"""Replay the firmware receive loop with fragmented, stalled and cancelled TLS reads."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "src/core/nexus_bridge.cpp").read_text()
fragment = src[src.index("        // A secure read"):src.index("    } else if (status <= 0)")]
mock = r"""
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstring>
#include <string>
#include <cstdint>
uint32_t tick;
std::atomic<bool> cancelled{false};
uint32_t millis(){return tick;}
void delay(uint32_t n){tick+=n;}
uint8_t primeBuffer[960000];
size_t primeLength;
void primeErase(){memset(primeBuffer,0,primeLength);primeLength=0;}
struct Client {
    int mode;
    int available(){
        if(mode==3 && primeLength>12000)cancelled=true;
        if(mode==1 && primeLength>0)return 0;
        if(mode==2 && primeLength>0)return 0;
        if(mode==4)return 1;
        return tick%10==0?8192:0;
    }
    bool connected(){return mode!=2;}
    int read(uint8_t *p,size_t n){
        assert(n<=4096);
        tick+=2;
        if(mode==5)return -1;
        n=std::min(n,size_t(2301));
        memset(p,42,n);
        return int(n);
    }
};
std::string receive(Client &client,int n){
"""
main = """
}
int main(){
    for(int mode=0;mode<6;mode++){
        tick=0xffffff00u;
        primeErase();
        cancelled=false;
        Client client{mode};
        std::string result=receive(client,sizeof primeBuffer);
        if(mode==0){
            assert(result=="PCM" && primeLength==sizeof primeBuffer);
            for(auto b:primeBuffer)assert(b==42);
        } else {
            assert(result=="Audio incomplet" && primeLength==0);
            for(auto b:primeBuffer)assert(b==0);
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    cpp = path / "test.cpp"
    cpp.write_text(mock + fragment + main)
    subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-O2",
                    "-fsanitize=undefined,address", cpp, "-o", path/"test"], check=True)
    subprocess.run([path/"test"], check=True, timeout=10)
    print("Six TLS stream cases passed")
