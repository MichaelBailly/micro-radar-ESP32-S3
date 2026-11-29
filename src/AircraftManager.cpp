#include "AircraftManager.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <ArduinoJson.h>

void AircraftManager::Initialise()
{
    // calculate how often we can call OpenSky API before being rate limited
    constexpr int MS_PER_DAY = 24 * 60 * 60 * 1000;
    constexpr int ANONYMOUS_TOKENS_PER_DAY = 400;
    constexpr int AUTHED_TOKENS_PER_DAY = 4000;
    constexpr int TOKEN_BUFFER = 3;

    const bool hasCredentials = !config.openskyClientId.isEmpty()
                             && !config.openskyClientSecret.isEmpty();
    const int dailyRequestBudget = (hasCredentials ? AUTHED_TOKENS_PER_DAY : ANONYMOUS_TOKENS_PER_DAY) - TOKEN_BUFFER;

    fetchInterval = MS_PER_DAY / dailyRequestBudget;

    // run the (blocking) fetch cycle on its own task so the render loop never stalls;
    // core 0 hosts the WiFi stack, the render loop stays on core 1
    dataMutex = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(FetchTaskEntry, "AircraftFetch", 16384, this, 1, &fetchTask, 0);
}

void AircraftManager::FetchTaskEntry(void* param)
{
    static_cast<AircraftManager*>(param)->FetchTaskLoop();
}

void AircraftManager::FetchTaskLoop()
{
    TickType_t lastWake = xTaskGetTickCount();

    for (;;) {
        FetchAircraftData();
        vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(fetchInterval));
    }
}

void AircraftManager::FetchAircraftData()
{
    // auth
    const String token = authHandler.GetValidToken(
        config.openskyClientId,
        config.openskyClientSecret
    );

    std::vector<std::pair<String, String>> headers = {};
    if (!token.isEmpty()) headers.push_back({ "Authorization", "Bearer " + token });

    // expand longitude query span by 1/cos(lat) so the circular radar view is covered East–West
    const double lonSpan = radar::ComputeLonSpan(config.latitude, config.radius);

    // request
    HttpResult result = http.Get(
        "https://opensky-network.org/api/states/all",
        {
            {"lamin", String(config.latitude - config.radius, 6)},
            {"lamax", String(config.latitude + config.radius, 6)},
            {"lomin", String(config.longitude - lonSpan, 6)},
            {"lomax", String(config.longitude + lonSpan, 6)}
        },
        headers
    );

    // If request failed, skip this update
    if (!result.success) {
        Serial.print("[WARN] OpenSky API request failed: ");
        Serial.println(result.errorMessage);
        fetchHealthy = false;
        return;
    }

    fetchHealthy = true;

    // track
    JsonDocument doc;
    deserializeJson(doc, result.response);
    auto aircraft = JsonParser::ParseArray<Aircraft>(doc["states"]);
    const unsigned long now = millis();

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) != pdTRUE)
        return;

    for (auto& ac : aircraft) {
        auto it = trackedAircraft.find(ac.icao24);
        if (it == trackedAircraft.end())
            trackedAircraft.emplace(ac.icao24, TrackedAircraft{ ac, now });
        else
            it->second.Update(ac, now);
    }

    // remove any planes that disappeared from the feed (O(N) via timestamp)
    for (auto it = trackedAircraft.begin(); it != trackedAircraft.end(); ) {
        if (it->second.lastSeen != now)
            it = trackedAircraft.erase(it);
        else
            ++it;
    }

    xSemaphoreGive(dataMutex);
}

void AircraftManager::BuildRenderSnapshot(std::vector<AircraftSnapshot>& out, unsigned long now)
{
    out.clear();

    if (dataMutex == nullptr || xSemaphoreTake(dataMutex, portMAX_DELAY) != pdTRUE)
        return;

    out.reserve(trackedAircraft.size());

    for (auto& [icao, tracked] : trackedAircraft) {
        if (tracked.state.onGround)
            continue;

        tracked.Tick(now);
        auto [predLat, predLon] = tracked.GetDisplayPosition(now);

        AircraftSnapshot snap{};
        snap.lat = predLat;
        snap.lon = predLon;
        snap.velocity = tracked.state.velocity;
        snap.baroAltitude = tracked.state.baroAltitude;
        snap.headingSin = tracked.headingSin;
        snap.headingCos = tracked.headingCos;

        const char* cs = tracked.state.callsign.c_str();
        size_t len = std::min(tracked.state.callsign.length(), sizeof(snap.callsign) - 1);
        while (len > 0 && cs[len - 1] == ' ')
            --len;
        std::memcpy(snap.callsign, cs, len);
        snap.callsign[len] = '\0';

        out.push_back(snap);
    }

    xSemaphoreGive(dataMutex);
}
