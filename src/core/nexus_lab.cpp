#include "nexus_lab.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "core/scrollableTextArea.h"
#include "core/sd_functions.h"
#include "hal/power/gauge.h"
#include "nexus_apps.h"
#include <WiFi.h>
#include <esp_system.h>
#include <esp_timer.h>

namespace {
using NexusLab::Op;
struct Calculation {
    Op op;
    const char *name, *first, *second, *unit;
};
constexpr Calculation tools[] = {
    {Op::Kinetic,    "Kinetic energy",    "Mass (kg)",        "Speed (m/s)",    "J"},
    {Op::Wave,       "Wavelength",        "Wave speed (m/s)", "Frequency (Hz)", "m"},
    {Op::Period,     "Period",            "Frequency (Hz)",   nullptr,          "s"},
    {Op::LightTime,  "Light travel time", "Distance (AU)",    nullptr,          "s"},
    {Op::Power,      "DC power",          "Voltage (V)",      "Current (A)",    "W"},
    {Op::Fahrenheit, "Celsius to F",      "Temp (C)",         nullptr,          "F"},
    {Op::Celsius,    "Fahrenheit to C",   "Temp (F)",         nullptr,          "C"},
    {Op::Root,       "Square root",       "x",                nullptr,          "" },
    {Op::Log,        "Log base 10",       "x",                nullptr,          "" },
    {Op::Ratio,      "Division",          "Numerator",        "Denominator",    "" }
};

bool number(const char *label, double &value) {
    String input = keyboard("", 22, label);
    input.trim();
    if (!input.length() || input[0] == 27) return false;
    input.replace(',', '.');
    if (NexusLab::parse(input.c_str(), value)) return true;
    displayWarning("Invalid number", true);
    return false;
}

void calculate(Calculation calc) {
    double a = 0, b = 0, result = 0;
    if (!number(calc.first, a) || (calc.second && !number(calc.second, b))) return;
    if (!NexusLab::compute(calc.op, a, b, result)) {
        displayWarning("Outside valid range", true);
        return;
    }
    ScrollableTextArea view(calc.name);
    char line[80];
    snprintf(line, sizeof(line), "%s = %.9g", calc.first, a);
    view.addLine(line);
    if (calc.second) {
        snprintf(line, sizeof(line), "%s = %.9g", calc.second, b);
        view.addLine(line);
    }
    snprintf(line, sizeof(line), "Result = %.9g %s", result, calc.unit);
    view.addLine(line);
    view.show(true);
}

void record() {
    if (!sdcardMounted && !setupSdCard()) {
        displayWarning("SD unavailable", true);
        return;
    }
    File csv = SD.open("/nexus_telemetry.csv", FILE_APPEND);
    if (!csv) {
        displayError("Cannot open CSV", true);
        return;
    }
    bool ok = csv.size() != 0 ||
              csv.print("uptime_ms,battery_pct,heap_bytes,free_psram_bytes,wifi_connected\n") > 0;
    int rows = 0;
    check(EscPress);
    check(SelPress);
    uint32_t last = millis() - 5000;
    while (ok && rows < 120 && !check(EscPress) && !check(SelPress)) {
        if (millis() - last >= 5000) {
            last = millis();
            int b = hal_gauge_get_percent();
            char line[96];
            int n = snprintf(
                line,
                sizeof(line),
                "%lld,%s,%u,%u,%d\n",
                (long long)(esp_timer_get_time() / 1000),
                b < 0 ? "" : String(b).c_str(),
                unsigned(ESP.getFreeHeap()),
                unsigned(ESP.getFreePsram()),
                WiFi.isConnected() ? 1 : 0
            );
            ok = n > 0 && n < int(sizeof(line)) && csv.write((const uint8_t *)line, n) == size_t(n);
            csv.flush();
            if (ok) ++rows;
            tft.fillScreen(0x0862);
            tft.setTextColor(0x6FBA, 0x0862);
            tft.setTextSize(1);
            tft.drawCentreString("SD  /  NEXUS TELEMETRY", tftWidth / 2, 15, 1);
            tft.setTextSize(2);
            tft.drawCentreString(String(rows) + " / 120", tftWidth / 2, 52, 1);
            tft.setTextSize(1);
            tft.drawCentreString("5 s interval   |   Back to stop", tftWidth / 2, 100, 1);
        }
        delay(35);
    }
    csv.close();
    if (!ok) displayError("CSV write failed", true);
    else displayTextLine("/nexus_telemetry.csv", true);
}
} // namespace
void nexusLab() {
    std::vector<Option> v;
    for (auto calc : tools) v.emplace_back(calc.name, [calc]() { calculate(calc); });
    v.push_back({"Back", []() {}});
    loopOptions(v, MENU_TYPE_SUBMENU, "POCKET LAB");
}
void nexusExperiment() {
    std::vector<Option> v = {
        {"Start CSV on SD (10 min)", record },
        {"Cancel",                   []() {}}
    };
    loopOptions(v, MENU_TYPE_SUBMENU, "EXPERIMENT");
}
void nexusDiagnostics() {
    ScrollableTextArea view("SELF DIAGNOSTIC");
    view.addLine(String("Uptime (s) ") + String((uint32_t)(esp_timer_get_time() / 1000000)));
    view.addLine(String("Reset reason (ESP-IDF) ") + int(esp_reset_reason()));
    view.addLine(String("CPU MHz ") + ESP.getCpuFreqMHz());
    view.addLine(String("Heap free KiB ") + ESP.getFreeHeap() / 1024);
    view.addLine(String("Heap minimum KiB ") + ESP.getMinFreeHeap() / 1024);
    view.addLine(
        String("PSRAM free/total KiB ") + ESP.getFreePsram() / 1024 + "/" + ESP.getPsramSize() / 1024
    );
    view.addLine(String("Flash MiB ") + ESP.getFlashChipSize() / 1048576);
    if (sdcardMounted) view.addLine(String("SD size MiB ") + String((uint32_t)(SD.cardSize() / 1048576)));
    else view.addLine("SD unmounted");
    view.addLine(
        WiFi.isConnected() ? String("Local IP ") + WiFi.localIP().toString() : String("WiFi offline")
    );
    int b = hal_gauge_get_percent();
    view.addLine(b < 0 ? String("Gauge unavailable") : String("Battery ") + b + "%");
    DeviceGaugeInfo g;
    if (b >= 0 && hal_gauge_get_info(g) && g.volt_mv > 0 && g.volt_mv < 65535) {
        view.addLine(String("Battery mV ") + g.volt_mv);
        if (g.remain_cap_mah >= 0 && g.remain_cap_mah < 65535)
            view.addLine(String("Remaining mAh ") + g.remain_cap_mah);
        if (!g.charging && g.time_to_empty_min > 0 && g.time_to_empty_min < 65535)
            view.addLine(String("Gauge estimate min ") + g.time_to_empty_min);
    }
    view.show(true);
}
