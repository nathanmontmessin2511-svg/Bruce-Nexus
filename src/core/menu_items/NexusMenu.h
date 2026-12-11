#pragma once
#include <MenuItemInterface.h>

class NexusMenu : public MenuItemInterface {
public:
    NexusMenu() : MenuItemInterface("NEXUS") {}
    void optionsMenu() override;
    void drawIcon(float scale) override;
    bool hasTheme() override { return false; }
    const String &themePath() override { static const String empty; return empty; }
};
