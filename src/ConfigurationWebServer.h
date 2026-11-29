#pragma once

#include <ESPAsyncWebServer.h>
#include <Preferences.h>

#include "RadarRenderer.h"

struct RadarConfig : public radar::RadarViewConfig {
    String openskyClientId;
    String openskyClientSecret;
};

class ConfigurationWebServer {
private:
    AsyncWebServer server;
    Preferences prefs;

public:
    ConfigurationWebServer() : server(80), prefs() {}
    ConfigurationWebServer(int port) : server(port), prefs() {}

    void Initialise();
    [[nodiscard]] RadarConfig LoadConfig();
};