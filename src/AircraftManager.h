#pragma once

#include <atomic>
#include <map>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "models/TrackedAircraft.h"
#include "ConfigurationWebServer.h"
#include "OpenSkyAuthTokenHandler.h"
#include "LGFX.h"

class AircraftManager
{
private:
    double lat = 0.0;
    double lon = 0.0;
    double rad = 0.2;
    std::map<String, TrackedAircraft> trackedAircraft;

    bool displayInfoText = true;
    bool displayTriangles = true;

    std::atomic<bool> fetchHealthy{ false };

    unsigned long fetchInterval = 0;

    SemaphoreHandle_t dataMutex = nullptr;
    TaskHandle_t fetchTask = nullptr;

    ConfigurationWebServer& configServer;
    OpenSkyAuthTokenHandler& authHandler;
    HttpRequestManager& http;
    LGFX& tft;

    void FetchAircraftData();
    void FetchTaskLoop();
    static void FetchTaskEntry(void* param);

    void DrawRadarCircles(LGFX_Sprite& backbuffer, uint32_t outerColour, uint32_t midColour, uint32_t innerColour) const;
    std::pair<int, int> ProjectCoordinateToScreen(float predLat, float predLon) const;
    void DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t textColour) const;
    void DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t colour) const;

public:
    AircraftManager(ConfigurationWebServer& config, OpenSkyAuthTokenHandler& auth, HttpRequestManager& httpManager, LGFX& tftGfx)
        : configServer(config), authHandler(auth), http(httpManager), tft(tftGfx)
    {
    }
    ~AircraftManager() = default;

    void Initialise();
    void Draw(LGFX_Sprite& backbuffer);
    bool IsFetchHealthy() const { return fetchHealthy.load(); }
};