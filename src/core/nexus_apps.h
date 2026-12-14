#pragma once
#include <Arduino.h>
void nexusDashboard();
void nexusControlMenu();
void nexusProtocolMenu();
void nexusScienceMenu();
void nexusSoundMenu();
void nexusSoundSettings();
void nexusUpdateMenu();
void nexusLocalCommandMenu();
void nexusActionMenu();
bool nexusSoundAlertActive();

// Future companion/AI providers may request these allowlisted local actions.
// No arbitrary shell, network, radio, or GPIO commands.
enum class NexusAction : uint8_t { Status, Blue, Cyan, Dim, Normal };
bool nexusExecuteLocalAction(NexusAction action, String &result);
void nexusLab();
void nexusExperiment();
void nexusDiagnostics();
