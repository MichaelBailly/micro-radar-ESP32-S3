#pragma once

#include <WiFiManager.h>

#include "RadarDisplay.h"

namespace WiFiManagerHelpers
{
    constexpr const char* WiFiManagerName = "MicroRadar-Setup";

    inline void ConfigureWiFiManager(WiFiManager& wm, RadarDisplay& display)
    {
        wm.setTitle("Micro Radar - Setup WiFi");
        wm.setCustomHeadElement("<style>body{background:#111;color:#00ff00;font-family:monospace;} div:has(> a){background:#00ff00;} a:hover{color:#111;}</style>");

        wm.setAPCallback([&display](WiFiManager* wifiManager) {
            display.ShowSetupApScreen(WiFiManagerName);
        });
    }
}
