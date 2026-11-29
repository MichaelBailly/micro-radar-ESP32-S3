#include <Arduino.h>
#include <unity.h>

#include <cmath>
#include <cstdio>
#include <vector>

#include "RadarDisplay.h"

static RadarDisplay display;

static std::vector<radar::AircraftSnapshot> MakeTestAircraft(size_t count, const radar::RadarViewConfig& cfg)
{
    std::vector<radar::AircraftSnapshot> list;
    list.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        const float angle = static_cast<float>(i) * 2.39996f;
        const float frac = 0.1f + 0.75f * (static_cast<float>(i % 10) / 10.0f);
        const float heading = static_cast<float>((i * 37) % 360) * radar::DEG_TO_RAD_F;

        radar::AircraftSnapshot ac{};
        ac.lat = static_cast<float>(cfg.latitude + std::sin(angle) * cfg.radius * frac);
        ac.lon = static_cast<float>(cfg.longitude + std::cos(angle) * cfg.radius * frac);
        ac.velocity = 220.0f;
        ac.baroAltitude = 10000.0f;
        ac.headingSin = std::sin(heading);
        ac.headingCos = std::cos(heading);
        std::snprintf(ac.callsign, sizeof(ac.callsign), "TST%03u", static_cast<unsigned>(i));
        list.push_back(ac);
    }
    return list;
}

static uint32_t MeasureAvgFrameUs(
    const radar::RadarViewConfig& cfg,
    const std::vector<radar::AircraftSnapshot>& aircraft,
    int frames,
    const char* label)
{
    const uint32_t start = micros();
    for (int i = 0; i < frames; ++i) {
        display.RenderFrame(cfg, aircraft, true, static_cast<unsigned long>(i * 33));
    }
    const uint32_t elapsed = micros() - start;
    const uint32_t avgUs = elapsed / frames;

    Serial.printf("[ESP32 PERF] %-24s | %d frames | avg %u us/frame (%.1f FPS)\n",
        label, frames, avgUs, 1000000.0f / avgUs);
    return avgUs;
}

void test_esp32_display_frame_rate_and_heap_stability()
{
    radar::RadarViewConfig cfg;
    cfg.latitude = 48.8566;
    cfg.longitude = 2.3522;
    cfg.radius = 0.5;
    cfg.showScanline = true;
    cfg.showInfoText = true;
    cfg.showTriangles = true;

    const auto empty = MakeTestAircraft(0, cfg);
    const auto typical = MakeTestAircraft(20, cfg);
    const auto heavy = MakeTestAircraft(50, cfg);

    // Warm up
    display.RenderFrame(cfg, typical, true, 0);

    const uint32_t heapBefore = ESP.getFreeHeap();

    const uint32_t avgEmptyUs = MeasureAvgFrameUs(cfg, empty, 60, "0 aircraft + sweep");
    const uint32_t avgTypicalUs = MeasureAvgFrameUs(cfg, typical, 60, "20 aircraft + sweep");
    const uint32_t avgHeavyUs = MeasureAvgFrameUs(cfg, heavy, 60, "50 aircraft + sweep");

    const uint32_t heapAfter = ESP.getFreeHeap();

    // Target: >= 30 FPS (<= 33,333 us/frame) on ESP32-S3 with 16-bit PSRAM backbuffer
    TEST_ASSERT_LESS_THAN_UINT32(33333, avgEmptyUs);
    TEST_ASSERT_LESS_THAN_UINT32(33333, avgTypicalUs);
    TEST_ASSERT_LESS_THAN_UINT32(40000, avgHeavyUs);

    // Zero heap leak across 180 rendered frames
    TEST_ASSERT_EQUAL_UINT32(heapBefore, heapAfter);
}

void setup()
{
    Serial.begin(115200);
    delay(2000);

    display.Initialise();

    UNITY_BEGIN();
    RUN_TEST(test_esp32_display_frame_rate_and_heap_stability);
    UNITY_END();
}

void loop()
{
}
