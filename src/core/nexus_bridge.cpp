#include "nexus_bridge.h"
#include "core/display.h"
#include "core/sd_functions.h"
#include "nexus_runtime.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <ctime>
#include <mbedtls/sha256.h>
#include <utility>
#include "nexus_voice.h"

namespace {
String bridgeUrl, bridgeToken, bridgeCA;
TaskHandle_t workerHandle = nullptr;
std::atomic<bool> cancelled{false};
std::atomic<bool> busy{false};

bool loadPairing() {
    if (!sdcardMounted && !setupSdCard()) return false;
    File cfg = SD.open("/nexus_bridge.txt", FILE_READ);
    if (!cfg || cfg.size() > 256) {
        if (cfg) cfg.close();
        return false;
    }
    String url = cfg.readStringUntil('\n');
    String token = cfg.readStringUntil('\n');
    cfg.close();
    url.trim();
    token.trim();
    if (!url.startsWith("https://") || !url.endsWith(":8443") || token.length() != 64) return false;
    String host = url.substring(8, url.length() - 5);
    IPAddress ip;
    if (!ip.fromString(host) || ip.toString() != host) return false;
    if (!(ip[0] == 10 || (ip[0] == 172 && ip[1] >= 16 && ip[1] <= 31) || (ip[0] == 192 && ip[1] == 168)))
        return false;
    for (unsigned i = 0; i < token.length(); i++) {
        char c = token[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    File pem = SD.open("/nexus_ca.pem", FILE_READ);
    if (!pem || pem.size() > 4096 || pem.size() < 200) {
        if (pem) pem.close();
        return false;
    }
    String ca = pem.readString();
    pem.close();
    if (!ca.startsWith("-----BEGIN CERTIFICATE-----") || ca.indexOf("-----END CERTIFICATE-----") < 0)
        return false;
    unsigned char digest[32];
    if (mbedtls_sha256((const unsigned char *)ca.c_str(), ca.length(), digest, 0) != 0) return false;
    char fingerprint[17];
    for (int i = 0; i < 8; i++) snprintf(fingerprint + 2 * i, 3, "%02x", digest[i]);
    bool confirmed = false;
    std::vector<Option> menu = {
        {"Cancel",                            []() {}                             },
        {String("PEM SHA256 ") + fingerprint, []() {}                             },
        {"Trust " + host,                     [&confirmed]() { confirmed = true; }}
    };
    loopOptions(menu, MENU_TYPE_SUBMENU, "Compare with Mac");
    if (!confirmed) return false;
    bridgeUrl = std::move(url);
    bridgeToken = std::move(token);
    bridgeCA = std::move(ca);
    return true;
}

String requestBridge(const char *question, NexusService service) {
    static const char *paths[] = {
        "/ask",
        "/health",
        "/earth/quake",
        "/earth/iss",
        "/earth/solar",
        "/earth/sun",
        "/earth/asteroid",
        "/earth/weather",
        "/earth/air",
        "/mac/status",
        "/mac/play",
        "/mac/mute",
        "/mac/note", "/voice", "/speech", "/memory", "/live"
    };
    static_assert(sizeof(paths) / sizeof(paths[0]) == int(NexusService::Live) + 1, "Route mismatch");
    if (unsigned(service) >= sizeof(paths) / sizeof(paths[0])) return "Route invalide";
    bool readOnly = service != NexusService::Ask && service < NexusService::Play;
    if (WiFi.status() != WL_CONNECTED) return "WiFi disconnected";
    if (time(nullptr) < 1700000000) return "Set clock / sync WiFi time before TLS";
    WiFiClientSecure client;
    client.setCACert(bridgeCA.c_str());
    client.setHandshakeTimeout(12);
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(35000);
    http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    if (!http.begin(client, bridgeUrl + paths[unsigned(service)])) return "Bridge setup failed";
    http.addHeader("Authorization", "Bearer " + bridgeToken);
    if (cancelled.load()) {
        http.end();
        return "";
    }
    int status;
    if (service == NexusService::Transcribe || service == NexusService::Speech) {
        if (!primeBuffer || !primeLength || primeLength > (service == NexusService::Speech ? 720u : 192000u))
            return "Buffer audio invalide";
        http.addHeader("Content-Type", service == NexusService::Speech ? "text/plain" : "application/octet-stream");
        status = http.POST(primeBuffer,primeLength);
        primeErase();
    } else if (readOnly) status = http.GET();
    else {
        http.addHeader("Content-Type", "text/plain; charset=utf-8");
        status = http.POST(String(question));
    }
    String result;
    if (status == 200 && service == NexusService::Speech) {
        int n = http.getSize();
        if (n <= 0 || n > int(primeCapacity) || n % 2) return "Format audio invalide";
        // A secure read can return -1 between TLS records. Wait for available
        // bytes, check cancellation and enforce both idle and absolute deadlines.
        uint32_t start = millis(), progress = start;
        while (primeLength < size_t(n) && !cancelled.load() &&
               millis() - start < 25000 && millis() - progress < 4000) {
            int available = client.available();
            if (available <= 0) {
                if (!client.connected()) break;
                delay(2);
                continue;
            }
            size_t chunk = std::min(size_t(available), size_t(n) - primeLength);
            int got = client.read(primeBuffer + primeLength, std::min(size_t(4096), chunk));
            if (got > 0) {
                primeLength += size_t(got);
                progress = millis();
            } else delay(2);
        }
        if (primeLength == size_t(n) && !cancelled.load()) return "PCM";
        primeErase();
        return "Audio incomplet";
    } else if (status <= 0)
        result = "Mac unreachable or TLS check failed. Check WiFi, clock, IP, CA and Mac server.";
    else if (status == 429) result = "Rate limit. Try later.";
    else if (http.getSize() < 0 || http.getSize() > 720) result = "Invalid bridge response size";
    else {
        result = http.getString();
        if (!result.length() || result.length() != http.getSize()) result = "Incomplete response";
        if (status != 200) result = "Error " + String(status) + ": " + result;
    }
    http.end();
    return result;
}
void worker(void *) {
    char question[257];
    NexusService service;
    while (true) {
        if (busy.load() && nexusAiTakeRequest(question, sizeof(question), service)) {
            if (!cancelled.load()) {
                String result = requestBridge(question, service);
                if (!cancelled.load()) nexusAiPublishReply(result.c_str());
            }
            if (cancelled.load()) {
                primeErase();
                nexusAiSetState(NexusAiState::Idle);
            }
            nexusBridgeRelease();
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
} // namespace
bool nexusBridgeBusy() { return busy.load(); }
void nexusBridgeReserve() {
    cancelled.store(false);
    busy.store(true);
}
void nexusBridgeRelease() { busy.store(false); }
void nexusBridgeCancel() { cancelled.store(true); }
void nexusBridgeConnect() {
    if (nexusIsLocked()) return;
    if (busy.load()) {
        displayWarning("Request still active", true);
        return;
    }
    if (!loadPairing()) {
        displayWarning("Pairing unchanged. Check SD files", true);
        return;
    }
    if (!workerHandle && xTaskCreate(worker, "NexusBridge", 12288, nullptr, 1, &workerHandle) != pdPASS) {
        workerHandle = nullptr;
        displayError("Not enough memory", true);
        return;
    }
    if (!nexusAiAttach()) {
        displayError("Could not create AI queues", true);
        return;
    }
    displayTextLine("Pairing loaded. Test connection.", true);
}
