#include <unity.h>

#include <cmath>

#include "RadarRenderer.h"

static radar::RadarViewConfig MakeConfig(double lat, double lon, double rad)
{
    radar::RadarViewConfig cfg;
    cfg.latitude = lat;
    cfg.longitude = lon;
    cfg.radius = rad;
    return cfg;
}

void test_project_center_maps_to_screen_center()
{
    const auto cfg = MakeConfig(48.8566, 2.3522, 0.5);
    const float cosLat = static_cast<float>(radar::ComputeCosRefLat(cfg.latitude));

    auto [x, y] = radar::ProjectCoordinateToScreen(48.8566f, 2.3522f, cfg, cosLat);
    TEST_ASSERT_EQUAL_INT(radar::CENTRE, x);
    TEST_ASSERT_EQUAL_INT(radar::CENTRE, y);
}

void test_project_north_south_symmetry()
{
    const auto cfg = MakeConfig(45.0, 10.0, 1.0);
    const float cosLat = static_cast<float>(radar::ComputeCosRefLat(cfg.latitude));

    auto [nx, ny] = radar::ProjectCoordinateToScreen(46.0f, 10.0f, cfg, cosLat);
    auto [sx, sy] = radar::ProjectCoordinateToScreen(44.0f, 10.0f, cfg, cosLat);

    TEST_ASSERT_EQUAL_INT(radar::CENTRE, nx);
    TEST_ASSERT_EQUAL_INT(radar::CENTRE, sx);
    TEST_ASSERT_EQUAL_INT(0, ny);
    TEST_ASSERT_EQUAL_INT(radar::CENTRE + radar::OUTER_RADIUS, sy);
}

void test_project_east_west_applies_cos_latitude_aspect_ratio()
{
    // At 60 deg N, cos(60) = 0.5: 1 deg of longitude covers half the ground distance of 1 deg of latitude.
    const auto cfg = MakeConfig(60.0, 0.0, 1.0);
    const float cosLat = static_cast<float>(radar::ComputeCosRefLat(cfg.latitude));

    auto [exHalf, eyHalf] = radar::ProjectCoordinateToScreen(60.0f, 1.0f, cfg, cosLat);
    TEST_ASSERT_EQUAL_INT(radar::CENTRE, eyHalf);
    TEST_ASSERT_INT_WITHIN(1, radar::CENTRE + radar::OUTER_RADIUS / 2, exHalf);

    // Full lon span (radius / cos(60) = 2.0 deg) should land right on the eastern edge.
    const float lonSpan = static_cast<float>(radar::ComputeLonSpan(cfg.latitude, cfg.radius));
    auto [exEdge, eyEdge] = radar::ProjectCoordinateToScreen(60.0f, lonSpan, cfg, cosLat);
    TEST_ASSERT_EQUAL_INT(radar::CENTRE, eyEdge);
    TEST_ASSERT_INT_WITHIN(1, radar::CENTRE + radar::OUTER_RADIUS, exEdge);
}

void test_polar_latitude_clamps_safely()
{
    const double cosPole = radar::ComputeCosRefLat(90.0);
    TEST_ASSERT_TRUE(cosPole >= 0.05);
    TEST_ASSERT_TRUE(std::isfinite(radar::ComputeLonSpan(90.0, 0.5)));
}

void test_circular_bounds_culling()
{
    // Center and cardinal edge points are inside
    TEST_ASSERT_TRUE(radar::IsInsideRadar(radar::CENTRE, radar::CENTRE));
    TEST_ASSERT_TRUE(radar::IsInsideRadar(radar::CENTRE + radar::OUTER_RADIUS, radar::CENTRE));
    TEST_ASSERT_TRUE(radar::IsInsideRadar(radar::CENTRE, radar::CENTRE - radar::OUTER_RADIUS));

    // Corners of the 480x480 square are outside the circular bezel
    TEST_ASSERT_FALSE(radar::IsInsideRadar(0, 0));
    TEST_ASSERT_FALSE(radar::IsInsideRadar(radar::SCREEN_SIZE - 1, radar::SCREEN_SIZE - 1));
    TEST_ASSERT_FALSE(radar::IsInsideRadar(radar::CENTRE + radar::OUTER_RADIUS + 1, radar::CENTRE));
}

void test_label_placement_flips_near_right_and_bottom_edges()
{
    constexpr int lineHeight = 19;

    // Normal quadrant: top-left anchored below-right of blip
    const auto normal = radar::ComputeLabelPlacement(radar::CENTRE, radar::CENTRE, lineHeight);
    TEST_ASSERT_EQUAL(radar::TextAlign::TopLeft, normal.align);
    TEST_ASSERT_TRUE(normal.textX > radar::CENTRE);
    TEST_ASSERT_TRUE(normal.baseY > radar::CENTRE);

    // Near right edge: flips to right-aligned left of blip
    const int rightX = radar::CENTRE + 120;
    const auto right = radar::ComputeLabelPlacement(rightX, radar::CENTRE, lineHeight);
    TEST_ASSERT_EQUAL(radar::TextAlign::TopRight, right.align);
    TEST_ASSERT_TRUE(right.textX < rightX);

    // Near bottom edge: flips above blip
    const int bottomY = radar::CENTRE + 150;
    const auto bottom = radar::ComputeLabelPlacement(radar::CENTRE, bottomY, lineHeight);
    TEST_ASSERT_TRUE(bottom.baseY < bottomY);
}

void test_palette_healthy_vs_unhealthy()
{
    const auto healthy = radar::GetPalette(true);
    const auto unhealthy = radar::GetPalette(false);

    // Healthy sweep is green-only; unhealthy sweep is greyscale
    TEST_ASSERT_EQUAL_UINT8(0, healthy.sweepR);
    TEST_ASSERT_EQUAL_UINT8(1, healthy.sweepG);
    TEST_ASSERT_EQUAL_UINT8(0, healthy.sweepB);

    TEST_ASSERT_EQUAL_UINT8(1, unhealthy.sweepR);
    TEST_ASSERT_EQUAL_UINT8(1, unhealthy.sweepG);
    TEST_ASSERT_EQUAL_UINT8(1, unhealthy.sweepB);

    // RGB565 pure green (0,255,0) = 0x07E0
    TEST_ASSERT_EQUAL_HEX16(0x07E0, healthy.blip);
}

static int RunRadarMathTests()
{
    UNITY_BEGIN();
    RUN_TEST(test_project_center_maps_to_screen_center);
    RUN_TEST(test_project_north_south_symmetry);
    RUN_TEST(test_project_east_west_applies_cos_latitude_aspect_ratio);
    RUN_TEST(test_polar_latitude_clamps_safely);
    RUN_TEST(test_circular_bounds_culling);
    RUN_TEST(test_label_placement_flips_near_right_and_bottom_edges);
    RUN_TEST(test_palette_healthy_vs_unhealthy);
    return UNITY_END();
}

#ifdef ARDUINO
#include <Arduino.h>

void setup()
{
    delay(2000);
    RunRadarMathTests();
}

void loop() {}
#else
int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;
    return RunRadarMathTests();
}
#endif
