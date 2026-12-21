#include <unity.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "PlaneCardRenderer.h"

#ifndef ARDUINO
static std::atomic<bool> gTrackAllocs{ false };
static std::atomic<size_t> gAllocCount{ 0 };

__attribute__((noinline)) void* operator new(std::size_t size)
{
    if (gTrackAllocs.load(std::memory_order_relaxed))
        gAllocCount.fetch_add(1, std::memory_order_relaxed);
    void* ptr = std::malloc(size);
    if (!ptr)
        throw std::bad_alloc();
    return ptr;
}

__attribute__((noinline)) void operator delete(void* ptr) noexcept
{
    std::free(ptr);
}

__attribute__((noinline)) void operator delete(void* ptr, std::size_t) noexcept
{
    std::free(ptr);
}
#endif

namespace
{
    struct RecordingCanvas {
        int clearCalls = 0;
        int circleCalls = 0;
        int fillCircleCalls = 0;
        int fillRoundRectCalls = 0;
        int drawRoundRectCalls = 0;
        int triangleCalls = 0;
        int lineCalls = 0;
        int textDrawCalls = 0;
        int presentCalls = 0;
        bool sawSignalLostText = false;
        bool sawFeedStaleText = false;
        bool sawCallsignText = false;
        bool sawCloseHint = false;
        char expectedCallsign[16] = {};

        void Clear(uint16_t) { ++clearCalls; }
        void DrawCircle(int, int, int, uint16_t) { ++circleCalls; }
        void FillCircle(int, int, int, uint16_t) { ++fillCircleCalls; }
        void FillRoundRect(int, int, int, int, int, uint16_t) { ++fillRoundRectCalls; }
        void DrawRoundRect(int, int, int, int, int, uint16_t) { ++drawRoundRectCalls; }
        void FillTriangle(int, int, int, int, int, int, uint16_t) { ++triangleCalls; }
        void DrawLine(int, int, int, int, uint16_t) { ++lineCalls; }
        void SetTextColor(uint16_t) {}
        void SetTextSize(int) {}
        void SetTextAlign(radar::TextAlign) {}

        void DrawText(const char* text, int, int)
        {
            ++textDrawCalls;
            if (std::strcmp(text, "SIGNAL LOST") == 0)
                sawSignalLostText = true;
            if (std::strcmp(text, "FEED STALE") == 0)
                sawFeedStaleText = true;
            if (std::strcmp(text, "TAP TO CLOSE") == 0)
                sawCloseHint = true;
            if (expectedCallsign[0] != '\0' && std::strcmp(text, expectedCallsign) == 0)
                sawCallsignText = true;
        }

        void Present() { ++presentCalls; }
    };

    radar::RadarViewConfig MakeConfig(double lat, double lon, double rad)
    {
        radar::RadarViewConfig cfg;
        cfg.latitude = lat;
        cfg.longitude = lon;
        cfg.radius = rad;
        return cfg;
    }

    radar::AircraftSnapshot MakeAircraft(
        const char* icao,
        const char* callsign,
        float lat,
        float lon,
        float baroAlt = 10500.0f,
        float velocity = 240.0f)
    {
        radar::AircraftSnapshot ac{};
        ac.lat = lat;
        ac.lon = lon;
        ac.velocity = velocity;
        ac.baroAltitude = baroAlt;
        ac.geoAltitude = baroAlt + 180.0f;
        ac.trueTrack = 247.0f;
        ac.verticalRate = 6.35f;
        ac.headingSin = std::sin(247.0f * radar::DEG_TO_RAD_F);
        ac.headingCos = std::cos(247.0f * radar::DEG_TO_RAD_F);
        ac.category = 6; // HEAVY
        ac.positionSource = 0; // ADS-B
        std::snprintf(ac.icao24, sizeof(ac.icao24), "%s", icao);
        std::snprintf(ac.callsign, sizeof(ac.callsign), "%s", callsign);
        std::snprintf(ac.originCountry, sizeof(ac.originCountry), "France");
        std::snprintf(ac.squawk, sizeof(ac.squawk), "4312");
        return ac;
    }
}

void test_find_tapped_aircraft_hits_closest_inside_radius()
{
    const auto cfg = MakeConfig(48.8566, 2.3522, 0.5);
    const float cosLat = static_cast<float>(radar::ComputeCosRefLat(cfg.latitude));

    std::vector<radar::AircraftSnapshot> list;
    list.push_back(MakeAircraft("394a01", "AFR101", 48.8566f, 2.3522f)); // center
    list.push_back(MakeAircraft("394a02", "AFR202", 48.8866f, 2.3522f)); // slightly north
    list.push_back(MakeAircraft("394a03", "FAR999", 50.5000f, 2.3522f)); // outside radar

    auto [cx, cy] = radar::ProjectCoordinateToScreen(list[0].lat, list[0].lon, cfg, cosLat);
    auto [nx, ny] = radar::ProjectCoordinateToScreen(list[1].lat, list[1].lon, cfg, cosLat);

    // Direct tap on first aircraft
    TEST_ASSERT_EQUAL_INT(0, radar::FindTappedAircraft(cx, cy, cfg, list));

    // Slightly offset tap closer to second aircraft
    TEST_ASSERT_EQUAL_INT(1, radar::FindTappedAircraft(nx + 4, ny - 4, cfg, list));

    // Tap far from all aircraft misses
    TEST_ASSERT_EQUAL_INT(-1, radar::FindTappedAircraft(cx + 150, cy + 150, cfg, list));

    // Out-of-radar aircraft is never selectable
    auto [fx, fy] = radar::ProjectCoordinateToScreen(list[2].lat, list[2].lon, cfg, cosLat);
    TEST_ASSERT_EQUAL_INT(-1, radar::FindTappedAircraft(fx, fy, cfg, list));
}

void test_aviation_unit_conversions_and_formatting()
{
    TEST_ASSERT_INT_WITHIN(2, 32808, static_cast<int>(radar::MetersToFeet(10000.0f)));
    TEST_ASSERT_INT_WITHIN(1, 486, static_cast<int>(radar::MetersPerSecToKnots(250.0f)));
    TEST_ASSERT_INT_WITHIN(2, 1250, static_cast<int>(radar::MetersPerSecToFeetPerMin(6.35f)));

    // 1 degree of latitude is ~60 NM
    const float nm = radar::ComputeDistanceNm(48.0, 2.0, 49.0, 2.0);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 60.0f, nm);

    // Due North = 0 deg, Due East = 90 deg, Due South = 180 deg, Due West = 270 deg
    TEST_ASSERT_INT_WITHIN(1, 0, radar::ComputeBearingDeg(48.0, 2.0, 49.0, 2.0));
    TEST_ASSERT_INT_WITHIN(1, 90, radar::ComputeBearingDeg(0.0, 0.0, 0.0, 1.0));
    TEST_ASSERT_INT_WITHIN(1, 180, radar::ComputeBearingDeg(49.0, 2.0, 48.0, 2.0));
    TEST_ASSERT_INT_WITHIN(1, 270, radar::ComputeBearingDeg(0.0, 1.0, 0.0, 0.0));

    TEST_ASSERT_EQUAL_STRING("N", radar::CardinalDirection(0.0f));
    TEST_ASSERT_EQUAL_STRING("N", radar::CardinalDirection(359.0f));
    TEST_ASSERT_EQUAL_STRING("NE", radar::CardinalDirection(45.0f));
    TEST_ASSERT_EQUAL_STRING("SW", radar::CardinalDirection(225.0f));
    TEST_ASSERT_EQUAL_STRING("W", radar::CardinalDirection(270.0f));

    TEST_ASSERT_EQUAL_STRING("HEAVY", radar::CategoryName(6));
    TEST_ASSERT_EQUAL_STRING("ADS-B", radar::PositionSourceName(0));
    TEST_ASSERT_EQUAL_STRING("MLAT", radar::PositionSourceName(2));

    TEST_ASSERT_TRUE(radar::IsEmergencySquawk("7700"));
    TEST_ASSERT_TRUE(radar::IsEmergencySquawk("7600"));
    TEST_ASSERT_TRUE(radar::IsEmergencySquawk("7500"));
    TEST_ASSERT_FALSE(radar::IsEmergencySquawk("4312"));

    char buf[24];
    radar::FormatCommaInt(34500, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("34,500", buf);
    radar::FormatCommaInt(-1250, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("-1,250", buf);
    radar::FormatCommaInt(0, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("0", buf);
}

void test_plane_card_controller_lifecycle_and_signal_lost()
{
    const auto cfg = MakeConfig(48.8566, 2.3522, 0.5);
    radar::PlaneCardController ctrl;

    std::vector<radar::AircraftSnapshot> list = {
        MakeAircraft("394a01", "AFR123", 48.8566f, 2.3522f, 10000.0f, 230.0f)
    };

    // Tap empty space: stays closed
    ctrl.Update(true, 50, 50, cfg, list, 1000);
    TEST_ASSERT_FALSE(ctrl.IsCardOpen());
    ctrl.Update(false, 0, 0, cfg, list, 1050);

    // Tap center aircraft: opens card
    ctrl.Update(true, radar::CENTRE, radar::CENTRE, cfg, list, 1300);
    TEST_ASSERT_TRUE(ctrl.IsCardOpen());
    TEST_ASSERT_FALSE(ctrl.IsSignalLost());
    TEST_ASSERT_EQUAL_STRING("AFR123", ctrl.SelectedAircraft().callsign);

    // Holding finger down on subsequent frames does NOT close the card
    ctrl.Update(true, radar::CENTRE, radar::CENTRE, cfg, list, 1600);
    TEST_ASSERT_TRUE(ctrl.IsCardOpen());

    // Release finger
    ctrl.Update(false, 0, 0, cfg, list, 1650);
    TEST_ASSERT_TRUE(ctrl.IsCardOpen());

    // Live update refreshes selected aircraft altitude
    list[0].baroAltitude = 11200.0f;
    ctrl.Update(false, 0, 0, cfg, list, 2000);
    TEST_ASSERT_FALSE(ctrl.IsSignalLost());
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 11200.0f, ctrl.SelectedAircraft().baroAltitude);

    // Flight disappears from radar: card stays open with signalLost = true and last snapshot preserved
    std::vector<radar::AircraftSnapshot> empty;
    ctrl.Update(false, 0, 0, cfg, empty, 2500);
    TEST_ASSERT_TRUE(ctrl.IsCardOpen());
    TEST_ASSERT_TRUE(ctrl.IsSignalLost());
    TEST_ASSERT_EQUAL_STRING("AFR123", ctrl.SelectedAircraft().callsign);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 11200.0f, ctrl.SelectedAircraft().baroAltitude);

    // Flight reappears: signalLost clears
    ctrl.Update(false, 0, 0, cfg, list, 3000);
    TEST_ASSERT_TRUE(ctrl.IsCardOpen());
    TEST_ASSERT_FALSE(ctrl.IsSignalLost());

    // Tap anywhere closes the card
    ctrl.Update(true, 10, 10, cfg, list, 3500);
    TEST_ASSERT_FALSE(ctrl.IsCardOpen());
    TEST_ASSERT_FALSE(ctrl.IsSignalLost());
}

void test_render_plane_card_states_and_zero_allocations()
{
    const auto cfg = MakeConfig(48.8566, 2.3522, 0.5);
    const auto ac = MakeAircraft("394a01", "AFR123", 48.9566f, 2.4522f);

    // Live healthy state
    RecordingCanvas liveCanvas;
    std::snprintf(liveCanvas.expectedCallsign, sizeof(liveCanvas.expectedCallsign), "AFR123");
    radar::RenderPlaneCard(liveCanvas, cfg, ac, true, false);
    TEST_ASSERT_EQUAL_INT(1, liveCanvas.clearCalls);
    TEST_ASSERT_EQUAL_INT(1, liveCanvas.presentCalls);
    TEST_ASSERT_TRUE(liveCanvas.sawCallsignText);
    TEST_ASSERT_TRUE(liveCanvas.sawCloseHint);
    TEST_ASSERT_FALSE(liveCanvas.sawSignalLostText);
    TEST_ASSERT_FALSE(liveCanvas.sawFeedStaleText);
    TEST_ASSERT_EQUAL_INT(1, liveCanvas.triangleCalls); // compass heading arrow

    // Signal lost state
    RecordingCanvas lostCanvas;
    radar::RenderPlaneCard(lostCanvas, cfg, ac, true, true);
    TEST_ASSERT_TRUE(lostCanvas.sawSignalLostText);

    // Feed stale state
    RecordingCanvas staleCanvas;
    radar::RenderPlaneCard(staleCanvas, cfg, ac, false, false);
    TEST_ASSERT_TRUE(staleCanvas.sawFeedStaleText);

#ifndef ARDUINO
    // Verify zero heap allocations during card render
    gAllocCount.store(0, std::memory_order_relaxed);
    gTrackAllocs.store(true, std::memory_order_relaxed);
    for (int i = 0; i < 10; ++i) {
        radar::RenderPlaneCard(liveCanvas, cfg, ac, true, false);
    }
    gTrackAllocs.store(false, std::memory_order_relaxed);
    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(gAllocCount.load()));
#endif
}

static int RunPlaneCardTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_find_tapped_aircraft_hits_closest_inside_radius);
    RUN_TEST(test_aviation_unit_conversions_and_formatting);
    RUN_TEST(test_plane_card_controller_lifecycle_and_signal_lost);
    RUN_TEST(test_render_plane_card_states_and_zero_allocations);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>

void setup()
{
    delay(2000);
    RunPlaneCardTests();
}

void loop() {}
#else
int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    return RunPlaneCardTests();
}
#endif
