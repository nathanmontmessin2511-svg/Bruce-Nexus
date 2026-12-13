#include "nexus_bridge.h"
#include "nexus_runtime.h"
#include "core/display.h"
#include "core/sd_functions.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <atomic>
#include <ctime>

namespace {
String bridgeUrl, bridgeToken, bridgeCA;
TaskHandle_t workerHandle = nullptr;
std::atomic<bool> healthRequested{false};
std::atomic<bool> busy{false};

bool loadPairing() {
    if (!sdcardMounted && !setupSdCard()) return false;
    File cfg = SD.open("/nexus_bridge.txt", FILE_READ);
    if (!cfg || cfg.size() > 256) { if(cfg)cfg.close(); return false; }
    String url = cfg.readStringUntil('\n');
    String token = cfg.readStringUntil('\n');
    cfg.close();
    url.trim(); token.trim();
    if (!url.startsWith("https://") || !url.endsWith(":8443") || token.length()!=64) return false;
    String host = url.substring(8,url.length()-5);
    IPAddress ip;
    if (!ip.fromString(host)) return false;
    if (!(ip[0]==10 || (ip[0]==172 && ip[1]>=16 && ip[1]<=31) || (ip[0]==192 && ip[1]==168))) return false;
    for (unsigned i=0;i<token.length();i++) {
        char c=token[i];
        if (!((c>='0'&&c<='9')||(c>='a'&&c<='f'))) return false;
    }
    File pem = SD.open("/nexus_ca.pem", FILE_READ);
    if (!pem || pem.size()>4096 || pem.size()<200) { if(pem)pem.close(); return false; }
    String ca = pem.readString();
    pem.close();
    if (!ca.startsWith("-----BEGIN CERTIFICATE-----") || ca.indexOf("-----END CERTIFICATE-----")<0) return false;
    bridgeUrl=url;bridgeToken=token;bridgeCA=ca;
    return true;
}

String requestBridge(const char *question, bool health) {
    if(WiFi.status()!=WL_CONNECTED) return "WiFi disconnected";
    if(time(nullptr)<1700000000) return "Set clock / sync WiFi time before TLS";
    WiFiClientSecure client;
    client.setCACert(bridgeCA.c_str());
    client.setHandshakeTimeout(12);
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(35000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if(!http.begin(client,bridgeUrl+(health?"/health":"/ask")))return "Bridge setup failed";
    http.addHeader("Authorization","Bearer "+bridgeToken);
    int status;
    if(health) status=http.GET();
    else {
        http.addHeader("Content-Type","text/plain; charset=utf-8");
        status=http.POST(String(question));
    }
    String result;
    if(status<=0)result="Mac unreachable or TLS check failed. Check WiFi, clock, IP, CA and Mac server.";
    else if(http.getSize()<0 || http.getSize()>720)result="Invalid bridge response size";
    else {
        result=http.getString();
        if(result.length()>720)result.remove(720);
        if(status!=200)result="Error "+String(status)+": "+result;
    }
    http.end();
    return result;
}
void worker(void *) {
    char question[257];
    while(true) {
        if(!nexusIsLocked() && nexusAiReady()) {
            bool health=healthRequested.exchange(false);
            if(health || nexusAiTakeRequest(question,sizeof(question))) {
                busy.store(true);
                nexusAiSetState(NexusAiState::Thinking);
                String result=requestBridge(question,health);
                nexusAiPublishReply(result.c_str());
                busy.store(false);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
}
void nexusBridgeConnect(){
    if(nexusIsLocked())return;
    if(workerHandle){displayTextLine("Already configured; reboot to reload SD pairing",true);return;}
    if(!loadPairing()){displayWarning("Copy nexus_bridge.txt and nexus_ca.pem to SD root",true);return;}
    if(xTaskCreate(worker,"NexusBridge",10240,nullptr,1,&workerHandle)!=pdPASS){
        workerHandle=nullptr;displayError("Not enough memory",true);return;
    }
    if(!nexusAiAttach()){
        vTaskDelete(workerHandle);workerHandle=nullptr;displayError("Could not create AI queues",true);return;
    }
    displayTextLine("Mac bridge loaded. Test connection next.",true);
}
void nexusBridgeTest(){
    if(!workerHandle){displayWarning("Connect Mac bridge first",true);return;}
    if(busy.load()||nexusLedAiState()==NexusAiState::Thinking){displayWarning("Assistant busy",true);return;}
    nexusAiSetState(NexusAiState::Thinking);
    healthRequested.store(true);
    displayTextLine("Test queued; open Read latest reply",true);
}
