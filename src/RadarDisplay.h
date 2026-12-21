#pragma once

#include <vector>

#include "LGFX.h"
#include "PlaneCardRenderer.h"
#include "RadarRenderer.h"

class RadarDisplay
{
public:
    static constexpr int SCREEN_SIZE = radar::SCREEN_SIZE;

    RadarDisplay();

    bool Initialise();
    bool ReadTouch(int& x, int& y);
    void ShowConnectingScreen();
    void ShowSetupApScreen(const char* apName);
    void RenderFrame(
        const radar::RadarViewConfig& config,
        const std::vector<radar::AircraftSnapshot>& aircraft,
        bool fetchHealthy,
        unsigned long now
    );
    void RenderPlaneCard(
        const radar::RadarViewConfig& config,
        const radar::AircraftSnapshot& aircraft,
        bool fetchHealthy,
        bool signalLost
    );

private:
    LGFX tft;
    LGFX_Sprite backbuffer;
    int infoLineHeight = 18;
};
