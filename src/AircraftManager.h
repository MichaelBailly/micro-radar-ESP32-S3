#pragma once

#include <atomic>
#include <map>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "models/TrackedAircraft.h"
#include "ConfigurationWebServer.h"
#include "OpenSkyAuthTokenHandler.h"
#include "RadarRenderer.h"

using AircraftSnapshot = radar::AircraftSnapshot;

class AircraftManager
{
private:
    std::map<String, TrackedAircraft> trackedAircraft;

    std::atomic<bool> fetchHealthy{ false };

    unsigned long fetchInterval = 0;

    SemaphoreHandle_t dataMutex = nullptr;
    TaskHandle_t fetchTask = nullptr;

    const RadarConfig& config;
    OpenSkyAuthTokenHandler& authHandler;
    HttpRequestManager& http;

    void FetchAircraftData();
    void FetchTaskLoop();
    static void FetchTaskEntry(void* param);

public:
    AircraftManager(const RadarConfig& radarConfig, OpenSkyAuthTokenHandler& auth, HttpRequestManager& httpManager)
        : config(radarConfig), authHandler(auth), http(httpManager)
    {
    }
    ~AircraftManager() = default;

    void Initialise();
    void BuildRenderSnapshot(std::vector<AircraftSnapshot>& out, unsigned long now);
    bool IsFetchHealthy() const { return fetchHealthy.load(); }
};
