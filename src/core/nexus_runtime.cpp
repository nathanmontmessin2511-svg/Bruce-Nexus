#include "nexus_runtime.h"
#include "nexus_bridge.h"
#include "nexus_apps.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "core/scrollableTextArea.h"
#include "core/led_control.h"
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <esp_random.h>
#include <mbedtls/sha256.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

namespace {
std::atomic<bool> locked{false}, batteryEnabled{true}, aiLedEnabled{true}, bluePalette{false};
std::atomic<int> batteryThreshold{35};
std::atomic<NexusAiState> aiState{NexusAiState::Idle};
std::atomic<bool> backendReady{false};
std::atomic<uint32_t> replyAt{0};
QueueHandle_t requests = nullptr, replies = nullptr;
struct Request { NexusService service; char text[257]; };
struct Reply { char text[769]; };
String pinRecord;
bool firstSetup = false;
bool storageOK = false;
bool background = false;
bool wakeEnabled = false;
String wakePhrase = "Hey Nexus";

bool persistBool(const char *key, bool value) {
    Preferences p;
    if (!p.begin("nexus", false)) return false;
    bool ok = p.putBool(key, value) != 0;
    p.end();
    return ok;
}
bool persistInt(const char *key, int value) {
    Preferences p;
    if (!p.begin("nexus", false)) return false;
    bool ok = p.putInt(key, value) != 0;
    p.end();
    return ok;
}
bool persistString(const char *key, const String &value) {
    Preferences p;
    if (!p.begin("nexus", false)) return false;
    // Empty values are stored separately via remove().
    bool ok = value.isEmpty() ? (p.remove(key) || !p.isKey(key)) : p.putString(key, value) > 0;
    p.end();
    return ok;
}
bool validPin(const String &pin) {
    if (pin.length() != 4) return false;
    for (unsigned i = 0; i < 4; ++i) if (pin[i] < '0' || pin[i] > '9') return false;
    return true;
}
String pinDigest(const String &salt, const String &pin) {
    String material = salt + ":" + pin;
    unsigned char hash[32];
    if (mbedtls_sha256(reinterpret_cast<const unsigned char *>(material.c_str()),
                      material.length(), hash, 0) != 0) return "";
    char hex[65];
    for (unsigned i = 0; i < 32; ++i) snprintf(hex + i * 2, 3, "%02x", (unsigned)hash[i]);
    return String(hex);
}
bool matchesPin(const String &pin) {
    if (!validPin(pin)) return false;
    int split = pinRecord.indexOf(':');
    if (split <= 0) return false;
    String digest = pinDigest(pinRecord.substring(0, split), pin);
    String expected = pinRecord.substring(split + 1);
    if (digest.length() != 64 || expected.length() != 64) return false;
    unsigned char difference = 0;
    for (unsigned i = 0; i < 64; ++i) difference |= digest[i] ^ expected[i];
    return difference == 0;
}
String encoderPin(const char *subtitle) {
#ifndef HAS_ENCODER
    return num_keyboard("", 4, subtitle, true);
#else
    int digits[4] = {0,0,0,0};
    int pos = 0;
    drainRotarySteps();
    check(SelPress); check(EscPress); check(NextPress); check(PrevPress);
    bool redraw = true, firstDraw = true;
    bool held = false;
    uint32_t lastClick = millis();
    const uint16_t bg = 0x0862, accent = 0xF9E7, muted = 0x52AA;
    while (true) {
        if (redraw) {
            wakeUpScreen();
            if(firstDraw){tft.fillScreen(bg);firstDraw=false;}
            int w = tftWidth, h = tftHeight;
            int box = min(43, (w-35)/4), gap = 8;
            int left = (w-4*box-3*gap)/2, top = h/2-box/2+5;
            tft.setTextColor(accent,bg);
            tft.setTextSize(2);
            tft.drawCentreString("NEXUS LOCK",w/2,7,1);
            tft.setTextSize(1);
            tft.setTextColor(TFT_WHITE,bg);
            tft.drawCentreString(subtitle,w/2,30,1);
            for (int i=0;i<4;i++) {
                int x=left+i*(box+gap);
                uint16_t line=i==pos?accent:muted;
                tft.fillRoundRect(x,top,box,box,6,0x1904);
                tft.drawRoundRect(x,top,box,box,6,line);
                if (i==pos) tft.drawRoundRect(x+1,top+1,box-2,box-2,5,line);
                if (i<pos) tft.fillCircle(x+box/2,top+box/2,4,TFT_WHITE);
                else if (i==pos) {
                    tft.setTextColor(TFT_WHITE,0x1904);
                    tft.setTextSize(3);
                    tft.drawCentreString(String(digits[i]),x+box/2,top+(box-24)/2,1);
                }
            }
            tft.setTextSize(1);
            tft.setTextColor(TFT_WHITE,bg);
            tft.drawCentreString("Rotate: digit  |  Click: next",w/2,h-23,1);
            tft.drawCentreString("Back: previous",w/2,h-11,1);
            redraw = false;
        }
        int32_t steps=drainRotarySteps();
        if (steps) {
            check(NextPress);check(PrevPress);
            digits[pos]=(digits[pos]+(int)(steps%10)+10)%10;
            redraw=true;
        } else if (check(NextPress)) { digits[pos]=(digits[pos]+1)%10; redraw=true; }
        else if (check(PrevPress)) { digits[pos]=(digits[pos]+9)%10; redraw=true; }
        bool back=check(EscPress), select=check(SelPress);
#ifdef T_EMBED_1101
        // Both keys are active low on this board (interface.cpp). HAL repeats held keys.
        if (digitalRead(0)==HIGH && digitalRead(6)==HIGH) held=false;
        if (held) { delay(10); continue; }
        held=back||select;
#endif
        if (back) {
            lastClick=millis();
            if (pos==0) return String((char)27);
            --pos; digits[pos]=0; redraw=true;
        }
        else if (select && millis()-lastClick>160) {
            lastClick=millis();
            if (++pos==4) {
                String result="";
                for (int i=0;i<4;i++) result+=char('0'+digits[i]);
                return result;
            }
            digits[pos]=0;
            redraw=true;
        }
        delay(15);
    }
#endif
}

bool choosePin() {
    String pin = encoderPin("Choose 4-digit PIN");
    if (!validPin(pin)) return false;
    if (encoderPin("Confirm PIN") != pin) {
        displayWarning("PINs do not match", true);
        return false;
    }
    char salt[17];
    snprintf(salt, sizeof(salt), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
    String digest = pinDigest(String(salt), pin);
    if (digest.length() != 64) return false;
    String record = String(salt) + ":" + digest;
    if (!persistString("pin", record)) {
        displayError("PIN not saved", true);
        return false;
    }
    pinRecord = record;
    return true;
}
void restartLedRenderer() {
#ifdef HAS_RGB_LED
    ledSetup();
#endif
}
void changePin() {
    if (!pinRecord.isEmpty() && !matchesPin(encoderPin("Current PIN"))) {
        displayError("Incorrect PIN", true);
        return;
    }
    if (choosePin()) displayTextLine("Boot PIN saved", true);
}
void disablePin() {
    if (pinRecord.isEmpty()) return;
    if (!matchesPin(encoderPin("Current PIN"))) {
        displayError("Incorrect PIN", true);
        return;
    }
    if (persistString("pin", "")) {
        pinRecord = "";
        displayTextLine("Boot PIN disabled", true);
    } else displayError("Could not save setting", true);
}
void setThreshold(int value) {
    if (persistInt("bat_pct", value)) batteryThreshold.store(value);
}
void thresholdMenu() {
    std::vector<Option> entries = {
        {"15%", [](){setThreshold(15);}},
        {"25%", [](){setThreshold(25);}},
        {"35% (default)", [](){setThreshold(35);}},
        {"45%", [](){setThreshold(45);}},
        {"Back", [](){}}
    };
    loopOptions(entries, MENU_TYPE_SUBMENU, "Battery threshold");
}
void previewAiLed(NexusAiState state) {
    // Explicit visual demo only, never activates the microphone.
    if (backendReady.load()) {
        displayWarning("Disconnect backend before demo", true);
        return;
    }
    replyAt.store(millis());
    aiState.store(state);
    restartLedRenderer();
    displayTextLine("LED preview - no audio", false);
    delay(2400);
    aiState.store(NexusAiState::Idle);
}
void aiLedDemo() {
    std::vector<Option> entries = {
        {"Listening", [](){previewAiLed(NexusAiState::Listening);}},
        {"Thinking", [](){previewAiLed(NexusAiState::Thinking);}},
        {"Speaking", [](){previewAiLed(NexusAiState::Speaking);}},
        {"Reply", [](){previewAiLed(NexusAiState::Reply);}},
        {"Back", [](){}}
    };
    loopOptions(entries, MENU_TYPE_SUBMENU, "AI LED demo");
}
String history[3];
bool rememberLocal=true;
std::atomic<uint8_t> speechLevel{0};
String style = "Scientifique, humour sec et bienveillant";

void viewAnswer(const String &answer) {
    ScrollableTextArea view("NEXUS AI");
    view.fromString(answer);
    view.show(true);
}
void ask(bool translate = false, bool health = false) {
    if (!backendReady.load()) {
        displayWarning("Load Mac pairing first", true);
        return;
    }
    if (WiFi.status() != WL_CONNECTED) {
        displayWarning("Connect WiFi first", true);
        return;
    }
    if (nexusBridgeBusy()) {
        displayWarning("Previous request finishing", true);
        return;
    }
    String prompt;
    if (!health) {
        String prefix = "Reponds en francais. Style: " + style + ". ";
        if (translate) {
            String language = keyboard("", 24, "Target language");
            language.trim();
            if (!language.length() || language[0] == 27) return;
            prefix = "Traduis uniquement en " + language + " : ";
        }
        String input = keyboard("", 256 - prefix.length(), translate ? "Text to translate" : "Question");
        input.trim();
        if (!input.length() || input[0] == 27) return;
        prompt = prefix + input;
        if (prompt.length() > 256) {
            displayWarning("Text exceeds 256 bytes", true);
            return;
        }
    }
    String result=nexusCall(health?NexusService::Health:NexusService::Ask,prompt);
    if(!result.length())return;
    if (!health) {
        nexusRemember(result);
    }
    viewAnswer(result);
}
void readReply() {
    std::vector<Option> v;
    for (int i = 0; i < 3; i++)
        if (history[i].length())
            v.emplace_back(String("#") + String(i + 1) + " " + history[i].substring(0, 21), [i]() {
                viewAnswer(history[i]);
            });
    if (v.empty()) {
        displayTextLine("No replies in RAM", true);
        return;
    }
    v.push_back({"Clear local history", []() {
                     for (auto &h : history) h = "";
                 }});
    v.push_back({"Back", []() {}});
    loopOptions(v, MENU_TYPE_SUBMENU, "RECENT REPLIES");
}
} // namespace
String nexusCall(NexusService service,const String &prompt){
    if(nexusIsLocked() || !backendReady.load()){displayWarning("Charger le pont Mac",true);return "";}
    if(!WiFi.isConnected()){displayWarning("WiFi requis",true);return "";}
    if(nexusBridgeBusy()||prompt.length()>256){displayWarning("Pont occupe ou texte trop long",true);return "";}
    Request request{};
    request.service=service;
    prompt.toCharArray(request.text, sizeof(request.text));
    xQueueReset(replies);
    nexusBridgeReserve();
    aiState.store(NexusAiState::Thinking);
    if (xQueueSend(requests, &request, 0) != pdTRUE) {
        nexusBridgeRelease();
        aiState.store(NexusAiState::Idle);
        displayWarning("Queue busy", true);
        return "";
    }
    uint32_t start = millis(), tick = 0;
    check(EscPress);
    tft.fillScreen(0x0862);
    tft.setTextColor(0x6FBA, 0x0862);
    tft.setTextSize(1);
    tft.drawCentreString("NEXUS    /    HTTPS", tftWidth / 2, 18, 1);
    tft.drawCentreString("Back: cancel locally", tftWidth / 2, tftHeight - 20, 1);
    Reply reply{};
    while (xQueueReceive(replies, &reply, pdMS_TO_TICKS(40)) != pdTRUE) {
        uint32_t elapsed = millis() - start;
        if (check(EscPress) || nexusIsLocked() || isSleeping || isScreenOff || elapsed >= 60000) {
            nexusBridgeCancel();
            aiState.store(NexusAiState::Idle);
            displayTextLine("Attente fermee / envoi possible", true);
            return "";
        }
        if (elapsed >= tick) {
            tick = elapsed + 150;
            tft.fillRect(0, tftHeight / 2 - 12, tftWidth, 28, 0x0862);
            tft.drawCentreString(
                String("Waiting  ") + elapsed / 1000 + " s", tftWidth / 2, tftHeight / 2 - 10, 1
            );
            tft.fillRect(tftWidth / 2 - 54 + (elapsed / 150 % 10) * 11, tftHeight / 2 + 6, 10, 3, 0x6FBA);
        }
    }
    while(nexusBridgeBusy()) delay(1);
    return String(reply.text);
}
void nexusTranslate() { ask(true); }
bool nexusIsLocked() { return locked.load(); }
bool nexusPinConfigured() { return !pinRecord.isEmpty(); }
bool nexusBatteryEnabled() { return batteryEnabled.load(); }
int nexusBatteryThreshold() { return batteryThreshold.load(); }
bool nexusAiLedEnabled() { return aiLedEnabled.load(); }
bool nexusAiBluePalette() { return bluePalette.load(); }
NexusAiState nexusLedAiState() {
    auto state = aiState.load();
    if (state == NexusAiState::Reply && millis() - replyAt.load() >= 2000) {
        aiState.compare_exchange_strong(state, NexusAiState::Idle);
        return aiState.load();
    }
    return state;
}

void nexusInit() {
    Preferences p;
    storageOK = p.begin("nexus", false);
    if (!storageOK) return;
    batteryEnabled.store(p.getBool("bat_led", true));
    int pct = p.getInt("bat_pct", 35);
    batteryThreshold.store(pct >= 10 && pct <= 60 ? pct : 35);
    aiLedEnabled.store(p.getBool("ai_led", true));
    bluePalette.store(p.getBool("ai_blue", false));
    background = p.getBool("ai_bg", false);
    wakeEnabled = p.getBool("ai_wake", false);
    wakePhrase = p.getString("wake_phrase", "Hey Nexus");
    pinRecord = p.getString("pin", "");
    firstSetup = !p.getBool("setup_done", false);
    p.end();
    locked.store(firstSetup || !pinRecord.isEmpty());
}

static void finishBootLock() {
    locked.store(false);
#ifdef HAS_RGB_LED
    nexusLedRestoreAfterUnlock();
#endif
}

void nexusBootGate() {
    if (!storageOK) {
        displayWarning("NEXUS storage unavailable - PIN inactive", true);
        return;
    }
    if (firstSetup) {
#ifdef HAS_RGB_LED
        // Default only on first NEXUS setup, then preserve user preferences.
        bruceConfig.setLedColor(0x008CFF);
        bruceConfig.setLedEffect(LED_COLOR_BREATHE);
#endif
        if (pinRecord.isEmpty()) {
            displayTextLine("Create PIN; ESC skips setup", true);
            choosePin();
            // Cancel during first-time setup leaves boot protection disabled.
            persistBool("setup_done", true);
            firstSetup = false;
            finishBootLock();
            return;
        }
        persistBool("setup_done", true);
        firstSetup = false;
    }
    if (pinRecord.isEmpty()) {
        locked.store(false);
        return;
    }
    unsigned attempts = 0;
    while (true) {
        locked.store(true);
        String attempt=encoderPin("ENTER SECURITY PIN");
        if(attempt.length()==1 && attempt[0]==27) continue;
        if (matchesPin(attempt)) break;
#ifdef HAS_RGB_LED
        nexusLedPinError(true);
#endif
        displayError("PIN incorrect", false);
        ++attempts;
        delay(attempts >= 5 ? 5000 : 1200);
#ifdef HAS_RGB_LED
        nexusLedPinError(false);
#endif
    }
    finishBootLock();
}

bool nexusAiAttach() {
    // Publish the queues only after both allocations succeed.
    if (backendReady.load()) return true;
    requests = xQueueCreate(1, sizeof(Request));
    replies = xQueueCreate(1, sizeof(Reply));
    if (!requests || !replies) {
        if (requests) vQueueDelete(requests);
        if (replies) vQueueDelete(replies);
        requests = replies = nullptr;
        return false;
    }
    backendReady.store(true);
    return true;
}
bool nexusAiReady() { return backendReady.load(); }
NexusAiConfig nexusAiReadConfig() {
    // Backend should call when settings change, not from an audio ISR.
    Preferences p;
    if (!p.begin("nexus", true)) return {false, false, "Hey Nexus"};
    NexusAiConfig config{p.getBool("ai_bg", false), p.getBool("ai_wake", false),
                        p.getString("wake_phrase", "Hey Nexus")};
    p.end();
    if (nexusIsLocked()) {
        config.background = false;
        config.wakeEnabled = false;
    }
    if (!config.background) config.wakeEnabled = false;
    return config;
}
bool nexusAiTakeRequest(char *output, size_t capacity,NexusService &service) {
    if (!backendReady.load() || nexusIsLocked() || !output || capacity < 257)
        return false;
    Request request{};
    if (xQueueReceive(requests, &request, 0) != pdTRUE) return false;
    service=request.service;
    memcpy(output, request.text, sizeof(request.text));
    return true;
}
void nexusAiSetState(NexusAiState state) {
    if (backendReady.load() && !nexusIsLocked()) aiState.store(state);
}
void nexusAiPublishReply(const char *text) {
    if (!backendReady.load() || nexusIsLocked() || !text) return;
    Reply reply{};
    snprintf(reply.text, sizeof(reply.text), "%s", text);
    replyAt.store(millis());
    aiState.store(NexusAiState::Reply);
    xQueueOverwrite(replies, &reply);
}

uint8_t nexusVoiceLevel() { return speechLevel.load(); }
void nexusVoiceLevelSet(uint8_t level) { speechLevel.store(level); }
void nexusRemember(const String &answer) {
    if(!rememberLocal)return;
    history[2] = history[1];
    history[1] = history[0];
    history[0] = answer;
}
void nexusAiMenu() {
    while (true) {
        std::vector<Option> entries = {
            {backendReady.load() ? "Mac bridge configured" : "Mac bridge not configured", [](){
                displayTextLine(backendReady.load() ? "Bridge configured; test connection" : "Connect Mac bridge first", true);
            }},
            {"Load / renew pairing", nexusBridgeConnect},
            {"Test connection", [](){ask(false,true);}},
#ifdef T_EMBED_1101
            {"Parler / PRIME AI", nexusVoiceMenu},
            {"Memoire 3 tours / Mac", [](){rememberLocal=true;viewAnswer(nexusCall(NexusService::Memory,"on"));}},
            {"Oublier / Mac + carte", [](){
                for(auto &h:history) h="";
                viewAnswer(nexusCall(NexusService::Memory,"clear"));
            }},
            {"Memoire OFF + effacer", [](){
                rememberLocal=false;
                for(auto &h:history) h="";
                viewAnswer(nexusCall(NexusService::Memory,"off"));
            }},
#endif
            {"Ask in French", [](){ask();}},
            {"Translate text",nexusTranslate},
            {"Response style",[](){
                String next=keyboard(style,40,"Style (session)");
                next.trim();
                if(next.length() && next[0]!=27 && next.length()<=40)style=next;
            }},
            {"Recent replies (RAM)", readReply},
            {"LED animation demo", aiLedDemo},
            {"Local commands", nexusLocalCommandMenu},
            {"Local action list", nexusActionMenu},
            {"Back", [](){}}
        };
        int i = loopOptions(entries, MENU_TYPE_SUBMENU, "NEXUS AI");
        if (i < 0 || i == static_cast<int>(entries.size()) - 1) return;
    }
}
void nexusSettingsMenu() {
    while (true) {
        std::vector<Option> entries = {
            {String("Battery alert: ") + (batteryEnabled.load() ? "ON" : "OFF"), [](){
                bool v = !batteryEnabled.load();
                if (persistBool("bat_led", v)) batteryEnabled.store(v);
                restartLedRenderer();
            }},
            {String("Battery threshold: ") + batteryThreshold.load() + "%", thresholdMenu},
            {String("Boot PIN: ") + (pinRecord.isEmpty() ? "OFF" : "ON"), changePin},
            {"Disable boot PIN", disablePin},
            {String("AI LEDs: ") + (aiLedEnabled.load() ? "ON" : "OFF"), [](){
                bool v = !aiLedEnabled.load();
                if (persistBool("ai_led", v)) aiLedEnabled.store(v);
                restartLedRenderer();
            }},
            {String("AI palette: ") + (bluePalette.load() ? "BLUE" : "MULTI"), [](){
                bool v = !bluePalette.load();
                if (persistBool("ai_blue", v)) bluePalette.store(v);
            }},
            {String("Known WiFi at boot: ") + (bruceConfig.wifiAtStartup ? "ON" : "OFF"), [](){
                bruceConfig.setWifiAtStartup(!bruceConfig.wifiAtStartup);
                if(WiFi.getMode()==WIFI_STA)WiFi.setAutoReconnect(bruceConfig.wifiAtStartup!=0);
            }},
            {"Sound warning settings", nexusSoundSettings},
            {"Back", [](){}}
        };
        int i = loopOptions(entries, MENU_TYPE_SUBMENU, "NEXUS Settings");
        if (i < 0 || i == static_cast<int>(entries.size()) - 1) return;
    }
}
