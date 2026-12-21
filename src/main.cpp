#ifndef PIO_UNIT_TESTING

#include <Arduino.h>
#include <WiFiManager.h>
#include <vector>

#include "RadarDisplay.h"
#include "WiFiManagerHelpers.h"
#include "ConfigurationWebServer.h"
#include "HttpRequestManager.h"
#include "OpenSkyAuthTokenHandler.h"
#include "AircraftManager.h"

// Optional hard-coded Wi-Fi credentials. Leave both blank to skip pre-baking them and use the setup hotspot instead.
const char* preconfiguredWifiSsid = "";
const char* preconfiguredWifiPassword = "";

constexpr TickType_t FRAME_INTERVAL_TICKS = pdMS_TO_TICKS(33); // ~30 FPS cap

RadarDisplay display;
WiFiManager wm;
ConfigurationWebServer configServer;
RadarConfig radarConfig;
HttpRequestManager http;
OpenSkyAuthTokenHandler authHandler(http);
AircraftManager aircraftManager(radarConfig, authHandler, http);

std::vector<AircraftSnapshot> renderSnapshot;
radar::PlaneCardController planeCardController;
TickType_t lastFrameWake = 0;

void setup()
{
    Serial.begin(115200);
    // delay(1000); // avoids immediate serial output being cut off - uncomment if needed

    // initialise LGFX + screen (expander reset, panel init, backlight, 16-bit backbuffer)
    display.Initialise();

    // establish WiFi connection
    display.ShowConnectingScreen();

    WiFiManagerHelpers::ConfigureWiFiManager(wm, display);

    if (strlen(preconfiguredWifiSsid) > 0) {
        WiFi.begin(preconfiguredWifiSsid, preconfiguredWifiPassword);
        WiFi.waitForConnectResult();
    }

    wm.autoConnect(WiFiManagerHelpers::WiFiManagerName);

    // load configuration once (saving via web UI restarts the device)
    radarConfig = configServer.LoadConfig();

    // begin background server for configuration
    configServer.Initialise();

    // initialise aircraft manager
    aircraftManager.Initialise();

    lastFrameWake = xTaskGetTickCount();
}

void loop()
{
    const unsigned long now = millis();
    aircraftManager.BuildRenderSnapshot(renderSnapshot, now);

    int touchX = 0;
    int touchY = 0;
    const bool touchDown = display.ReadTouch(touchX, touchY);
    planeCardController.Update(touchDown, touchX, touchY, radarConfig, renderSnapshot, now);

    if (planeCardController.IsCardOpen()) {
        display.RenderPlaneCard(
            radarConfig,
            planeCardController.SelectedAircraft(),
            aircraftManager.IsFetchHealthy(),
            planeCardController.IsSignalLost()
        );
    } else {
        display.RenderFrame(radarConfig, renderSnapshot, aircraftManager.IsFetchHealthy(), now);
    }

    vTaskDelayUntil(&lastFrameWake, FRAME_INTERVAL_TICKS);
}

#endif // PIO_UNIT_TESTING
