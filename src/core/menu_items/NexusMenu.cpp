#include "NexusMenu.h"
#include "core/nexus_runtime.h"
#include "core/nexus_apps.h"
#include "core/led_control.h"
#include "core/scrollableTextArea.h"
#include <WiFi.h>

#ifdef T_EMBED_1101
void nexusPrimeLab();
void nexusMission();
#endif
namespace {
#ifdef HAS_RGB_LED
void applyPreset(uint32_t color, int effect) {
    bruceConfig.setLedColor(color);
    bruceConfig.setLedEffect(effect);
    ledSetup();
}
void rgbStudio() {
    while (true) {
        std::vector<Option> entries = {
            {String("RGB: ") + (bruceConfig.ledEnabled ? "ON" : "OFF"), []() {
                bruceConfig.setLedEnabled(bruceConfig.ledEnabled ? 0 : 1);
                beginLed();
            }},
            {"Nexus blue", []() { applyPreset(0x008CFF, LED_EFFECT_SOLID); }},
            {"Cyber purple", []() { applyPreset(0x9C36FF, LED_EFFECT_SOLID); }},
            {"Ice cyan", []() { applyPreset(0x00E8FF, LED_EFFECT_SOLID); }},
            {"Amber pulse", []() { applyPreset(0xFF9500, LED_COLOR_BREATHE); }},
            {"Rainbow", []() { applyPreset(0xFFFFFF, LED_EFFECT_RAINBOW_CHASE); }},
            {"Lights off", []() { applyPreset(0x000000, LED_EFFECT_SOLID); }},
            {"Color settings", []() { beginLed(); setLedColorConfig(); }},
            {"Brightness", []() { beginLed(); setLedBrightnessConfig(); }},
            {"Animation", []() { beginLed(); setLedEffectConfig(); }},
            {"Speed", []() { ledPreviewMode(true); setLedEffectSpeedConfig(); ledPreviewMode(false); }},
            {"Back", []() {}}
        };
        int i = loopOptions(entries, MENU_TYPE_SUBMENU, "NEXUS RGB");
        if (i < 0 || i == static_cast<int>(entries.size()) - 1) return;
    }
}
#endif
void statusMenu() {
    String message = "NEXUS 0.8\n";
    message += WiFi.status() == WL_CONNECTED ? "WiFi: connected\n" : "WiFi: offline\n";
    message += nexusAiReady() ? "AI: backend attached\n" : "AI: no backend yet\n";
    message += nexusPinConfigured() ? "Boot PIN: enabled" : "Boot PIN: not set";
    ScrollableTextArea view("NEXUS STATUS");
    view.fromString(message);
    view.show(true);
}
}
void NexusMenu::optionsMenu() {
    while (true) {
        std::vector<Option> entries = {
#ifdef T_EMBED_1101
            {"PRIME AI  /  V0.8", nexusAiMenu},
            {"MISSION CONTROL", nexusMission},
            {"PRIME LAB", nexusPrimeLab},
#endif
#ifdef HAS_RGB_LED
            {"RGB Studio", rgbStudio},
#endif
            {"Living OS", nexusDashboard},
            {"Self diagnostic", nexusDiagnostics},
            {"Pocket Lab", nexusLab},
            {"Experiment CSV", nexusExperiment},
#ifndef T_EMBED_1101
            {"NEXUS AI", nexusAiMenu},
#endif
            {"Control & links", nexusControlMenu},
            {"Protocols & functions", nexusProtocolMenu},
            {"Science & knowledge", nexusScienceMenu},
            {"Sound monitor (MIC)", nexusSoundMenu},
            {"OTA unavailable", nexusUpdateMenu},
            {"NEXUS Settings", nexusSettingsMenu},
            {"System status", statusMenu},
            {"Back", []() {}}
        };
        int i = loopOptions(entries, MENU_TYPE_SUBMENU, "NEXUS");
        if (i < 0 || i == static_cast<int>(entries.size()) - 1) return;
    }
}
void NexusMenu::drawIcon(float scale) {
    int r = static_cast<int>(28 * scale);
    if (r < 3) r = 3;
    int x = iconCenterX, y = iconCenterY, d = r / 2;
    uint16_t color = bruceConfig.priColor;
    tft.drawCircle(x, y, r, color);
    tft.drawCircle(x, y, r-2, color);
    tft.drawLine(x-d, y+d, x-d, y-d, color);
    tft.drawLine(x-d, y-d, x+d, y+d, color);
    tft.drawLine(x+d, y+d, x+d, y-d, color);
}
