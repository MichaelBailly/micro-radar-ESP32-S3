#pragma once

#include <vector>

#include "LGFX.h"
#include "RadarRenderer.h"

class RadarDisplay
{
public:
    static constexpr int SCREEN_SIZE = radar::SCREEN_SIZE;

    RadarDisplay();

    bool Initialise();
    void ShowConnectingScreen();
    void ShowSetupApScreen(const char* apName);
    void RenderFrame(
        const radar::RadarViewConfig& config,
        const std::vector<radar::AircraftSnapshot>& aircraft,
        bool fetchHealthy,
        unsigned long now
    );

private:
    LGFX tft;
    LGFX_Sprite backbuffer;
    int infoLineHeight = 18;
};
