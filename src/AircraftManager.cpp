#include "AircraftManager.h"

constexpr int SCREEN_SIZE = 480;
constexpr int SCREEN_SIZE_DIV_2 = (SCREEN_SIZE / 2);

#include <ArduinoJson.h>

void AircraftManager::Initialise()
{
    // get centre point + radius
    lat = configServer.GetStoredString("latitude").toDouble();
    lon = configServer.GetStoredString("longitude").toDouble();
    rad = configServer.GetStoredString("radius").toDouble();

    // configuration
    const String renderText = configServer.GetStoredString("infotext");
    const String renderTris = configServer.GetStoredString("triangle");
    if (!renderText.isEmpty()) displayInfoText = renderText == "true" ? true : false;
    if (!renderTris.isEmpty()) displayTriangles = renderTris == "true" ? true : false;

    // calculate how often we can call OpenSky API before being rate limited
    constexpr int MS_PER_DAY = 24 * 60 * 60 * 1000;
    constexpr int ANONYMOUS_TOKENS_PER_DAY = 400;
    constexpr int AUTHED_TOKENS_PER_DAY = 4000;
    constexpr int TOKEN_BUFFER = 3;
    const bool hasCredentials = !configServer.GetStoredString("opensky-id").isEmpty()
                             && !configServer.GetStoredString("opensky-secret").isEmpty();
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
        configServer.GetStoredString("opensky-id"),
        configServer.GetStoredString("opensky-secret")
    );

    std::vector<std::pair<String, String>> headers = {};
    if (!token.isEmpty()) headers.push_back({ "Authorization", "Bearer " + token });

    // request
    HttpResult result = http.Get(
        "https://opensky-network.org/api/states/all",
        {
          {"lamin", String(lat - rad)},
          {"lamax", String(lat + rad)},
          {"lomin", String(lon - rad)},
          {"lomax", String(lon + rad)}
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

    // remove any planes that disappeared from the feed
    for (auto it = trackedAircraft.begin(); it != trackedAircraft.end(); ) {
        bool aircraftPresent = std::any_of(aircraft.begin(), aircraft.end(), [&](const Aircraft& ac) { return ac.icao24 == it->first; });
        if (!aircraftPresent)
            it = trackedAircraft.erase(it);
        else
            ++it;
    }

    xSemaphoreGive(dataMutex);
}

void AircraftManager::Draw(LGFX_Sprite& backbuffer)
{
    const bool healthy = fetchHealthy.load();

    const uint32_t outerColour = healthy ? lgfx::color888(0, 200, 0) : lgfx::color888(140, 140, 140);
    const uint32_t midColour   = healthy ? lgfx::color888(0, 64, 0)  : lgfx::color888(64, 64, 64);
    const uint32_t innerColour = healthy ? lgfx::color888(0, 32, 0)  : lgfx::color888(32, 32, 32);
    const uint32_t blipColour  = healthy ? lgfx::color888(0, 255, 0) : lgfx::color888(200, 200, 200);
    const uint32_t textColour  = healthy ? lgfx::color888(0, 128, 0) : lgfx::color888(128, 128, 128);

    DrawRadarCircles(backbuffer, outerColour, midColour, innerColour);

    if (xSemaphoreTake(dataMutex, portMAX_DELAY) != pdTRUE)
        return;

    for (auto& [icao, tracked] : trackedAircraft) {
        if (tracked.state.onGround) continue;

        tracked.Tick();
        auto [predLat, predLon] = tracked.GetDisplayPosition();
        auto [x, y] = ProjectCoordinateToScreen(predLat, predLon);

        if (displayInfoText)
            DrawAircraftInfo(backbuffer, x, y, tracked, textColour);

        if (displayTriangles)
            DrawAircraftTriangle(backbuffer, x, y, tracked, blipColour);
        else
            backbuffer.fillCircle(x, y, 6, blipColour);
    }

    xSemaphoreGive(dataMutex);
}

void AircraftManager::DrawRadarCircles(LGFX_Sprite& backbuffer, uint32_t outerColour, uint32_t midColour, uint32_t innerColour) const
{
    constexpr int CENTRE = SCREEN_SIZE_DIV_2 - 1;
    constexpr int OUTER = SCREEN_SIZE_DIV_2 - 1;

    backbuffer.drawCircle(CENTRE, CENTRE, OUTER, outerColour);
    backbuffer.drawCircle(CENTRE, CENTRE, (OUTER / 3) * 2, midColour);
    backbuffer.drawCircle(CENTRE, CENTRE, OUTER / 3, innerColour);
}

std::pair<int, int> AircraftManager::ProjectCoordinateToScreen(float predLat, float predLon) const
{
    const float dLon = predLon - lon;
    const float dLat = predLat - lat;

    const float normLon = (dLon + rad) / (2.0f * rad);
    const float normLat = (dLat + rad) / (2.0f * rad);

    const int x = static_cast<int>(normLon * SCREEN_SIZE);
    const int y = static_cast<int>(SCREEN_SIZE - (normLat * SCREEN_SIZE));

    return { x, y };
}

void AircraftManager::DrawAircraftInfo(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t textColour) const
{
    constexpr int TEXT_SIZE = 2;
    const int lineHeight = tft.fontHeight() * TEXT_SIZE + 2;
    const int textOffset = 10;

    backbuffer.setTextSize(TEXT_SIZE);
    backbuffer.setTextColor(textColour);
    backbuffer.drawString(tracked.state.callsign, x + textOffset, y + textOffset);
    backbuffer.drawString(String(tracked.state.velocity) + "m/s", x + textOffset, y + textOffset + lineHeight);
    backbuffer.drawString(String(tracked.state.baroAltitude) + "m", x + textOffset, y + textOffset + lineHeight * 2);
}

void AircraftManager::DrawAircraftTriangle(LGFX_Sprite& backbuffer, int x, int y, const TrackedAircraft& tracked, uint32_t colour) const
{
    const float dx = std::sin(radians(tracked.state.trueTrack));
    const float dy = -std::cos(radians(tracked.state.trueTrack));
    const float px = -dy;
    const float py = dx;

    constexpr float TRIANGLE_LENGTH = 12.0f;
    constexpr float TRIANGLE_WIDTH = 6.0f;

    const float tipX = x + dx * TRIANGLE_LENGTH;
    const float tipY = y + dy * TRIANGLE_LENGTH;
    const float leftX = x - dx * TRIANGLE_LENGTH * 0.5f + px * TRIANGLE_WIDTH * 0.5f;
    const float leftY = y - dy * TRIANGLE_LENGTH * 0.5f + py * TRIANGLE_WIDTH * 0.5f;
    const float rightX = x - dx * TRIANGLE_LENGTH * 0.5f - px * TRIANGLE_WIDTH * 0.5f;
    const float rightY = y - dy * TRIANGLE_LENGTH * 0.5f - py * TRIANGLE_WIDTH * 0.5f;

    backbuffer.fillTriangle(tipX, tipY, leftX, leftY, rightX, rightY, colour);
}