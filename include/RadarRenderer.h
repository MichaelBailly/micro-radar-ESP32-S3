#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

namespace radar
{
    constexpr int SCREEN_SIZE = 480;
    constexpr int CENTRE = (SCREEN_SIZE / 2) - 1;
    constexpr int OUTER_RADIUS = (SCREEN_SIZE / 2) - 1;
    constexpr float DEG_TO_RAD_F = 0.017453292519943295f;

    constexpr float SWEEP_ARC_RAD = 0.70f;
    constexpr int SWEEP_SEGMENTS = 24;
    constexpr int TRAIL_MAX_BRIGHTNESS = 128;
    constexpr int LEAD_BRIGHTNESS = 200;
    constexpr int AIRCRAFT_TAP_RADIUS_PX = 36;

    enum class TextAlign : uint8_t {
        TopLeft,
        TopCenter,
        TopRight
    };

    struct RadarViewConfig {
        double latitude = 0.0;
        double longitude = 0.0;
        double radius = 0.2;
        bool showScanline = true;
        bool showInfoText = true;
        bool showTriangles = true;
    };

    struct AircraftSnapshot {
        float lat = 0.0f;
        float lon = 0.0f;
        float velocity = 0.0f;
        float baroAltitude = 0.0f;
        float geoAltitude = 0.0f;
        float trueTrack = 0.0f;
        float verticalRate = 0.0f;
        float headingSin = 0.0f;
        float headingCos = 1.0f;
        int category = 0;
        int positionSource = 0;
        bool spi = false;
        char icao24[8] = {};
        char callsign[12] = {};
        char originCountry[32] = {};
        char squawk[8] = {};
    };

    struct Palette {
        uint16_t outer;
        uint16_t mid;
        uint16_t inner;
        uint16_t blip;
        uint16_t text;
        uint8_t sweepR;
        uint8_t sweepG;
        uint8_t sweepB;
    };

    struct LabelPlacement {
        int textX;
        int baseY;
        TextAlign align;
    };

    constexpr uint16_t Color565(uint8_t r, uint8_t g, uint8_t b)
    {
        return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }

    inline Palette GetPalette(bool healthy)
    {
        if (healthy) {
            return {
                Color565(0, 200, 0),
                Color565(0, 64, 0),
                Color565(0, 32, 0),
                Color565(0, 255, 0),
                Color565(0, 128, 0),
                0, 1, 0
            };
        }

        return {
            Color565(140, 140, 140),
            Color565(64, 64, 64),
            Color565(32, 32, 32),
            Color565(200, 200, 200),
            Color565(128, 128, 128),
            1, 1, 1
        };
    }

    inline double ComputeCosRefLat(double latitudeDeg)
    {
        return std::max(0.05, std::cos(latitudeDeg * static_cast<double>(DEG_TO_RAD_F)));
    }

    inline double ComputeLonSpan(double latitudeDeg, double radiusDeg)
    {
        return radiusDeg / ComputeCosRefLat(latitudeDeg);
    }

    inline std::pair<int, int> ProjectCoordinateToScreen(
        float predLat,
        float predLon,
        const RadarViewConfig& config,
        float cosRefLat)
    {
        const float dLon = (predLon - static_cast<float>(config.longitude)) * cosRefLat;
        const float dLat = predLat - static_cast<float>(config.latitude);
        const float scale = static_cast<float>(OUTER_RADIUS) / static_cast<float>(config.radius);

        const int x = CENTRE + static_cast<int>(std::lround(dLon * scale));
        const int y = CENTRE - static_cast<int>(std::lround(dLat * scale));

        return { x, y };
    }

    inline bool IsInsideRadar(int x, int y)
    {
        const int dx = x - CENTRE;
        const int dy = y - CENTRE;
        return (dx * dx + dy * dy) <= (OUTER_RADIUS * OUTER_RADIUS);
    }

    inline int FindTappedAircraft(
        int tapX,
        int tapY,
        const RadarViewConfig& config,
        const std::vector<AircraftSnapshot>& aircraft,
        int hitRadiusPx = AIRCRAFT_TAP_RADIUS_PX)
    {
        if (aircraft.empty() || hitRadiusPx <= 0)
            return -1;

        const float cosRefLat = static_cast<float>(ComputeCosRefLat(config.latitude));
        const int maxDistSq = hitRadiusPx * hitRadiusPx;

        int bestIdx = -1;
        int bestDistSq = maxDistSq + 1;

        for (size_t i = 0; i < aircraft.size(); ++i) {
            auto [x, y] = ProjectCoordinateToScreen(aircraft[i].lat, aircraft[i].lon, config, cosRefLat);
            if (!IsInsideRadar(x, y))
                continue;

            const int dx = tapX - x;
            const int dy = tapY - y;
            const int distSq = dx * dx + dy * dy;
            if (distSq <= maxDistSq && distSq < bestDistSq) {
                bestDistSq = distSq;
                bestIdx = static_cast<int>(i);
            }
        }

        return bestIdx;
    }

    inline LabelPlacement ComputeLabelPlacement(int x, int y, int infoLineHeight)
    {
        constexpr int TEXT_OFFSET = 10;
        const bool alignRight = (x > CENTRE + 70);
        const bool placeAbove = (y > CENTRE + 110);

        return {
            alignRight ? (x - TEXT_OFFSET) : (x + TEXT_OFFSET),
            placeAbove ? (y - TEXT_OFFSET - infoLineHeight * 3) : (y + TEXT_OFFSET),
            alignRight ? TextAlign::TopRight : TextAlign::TopLeft
        };
    }

    template <typename Canvas>
    void DrawRadarSweep(Canvas& canvas, unsigned long now, const Palette& palette)
    {
        const float leadAngle = now / 3000.0f;
        const float step = SWEEP_ARC_RAD / SWEEP_SEGMENTS;
        float theta = leadAngle - SWEEP_ARC_RAD;

        int prevX = CENTRE + static_cast<int>(std::cos(theta) * OUTER_RADIUS);
        int prevY = CENTRE + static_cast<int>(std::sin(theta) * OUTER_RADIUS);

        for (int i = 1; i <= SWEEP_SEGMENTS; ++i) {
            theta += step;
            const int currX = CENTRE + static_cast<int>(std::cos(theta) * OUTER_RADIUS);
            const int currY = CENTRE + static_cast<int>(std::sin(theta) * OUTER_RADIUS);

            const float t = static_cast<float>(i) / SWEEP_SEGMENTS;
            const uint8_t brightness = static_cast<uint8_t>(t * TRAIL_MAX_BRIGHTNESS);
            const uint16_t colour = Color565(
                palette.sweepR * brightness,
                palette.sweepG * brightness,
                palette.sweepB * brightness
            );

            canvas.FillTriangle(CENTRE, CENTRE, prevX, prevY, currX, currY, colour);
            prevX = currX;
            prevY = currY;
        }

        const uint16_t leadColour = Color565(
            palette.sweepR * LEAD_BRIGHTNESS,
            palette.sweepG * LEAD_BRIGHTNESS,
            palette.sweepB * LEAD_BRIGHTNESS
        );
        canvas.DrawLine(CENTRE, CENTRE, prevX, prevY, leadColour);
    }

    template <typename Canvas>
    void DrawRadarCircles(Canvas& canvas, const Palette& palette)
    {
        canvas.DrawCircle(CENTRE, CENTRE, OUTER_RADIUS, palette.outer);
        canvas.DrawCircle(CENTRE, CENTRE, (OUTER_RADIUS / 3) * 2, palette.mid);
        canvas.DrawCircle(CENTRE, CENTRE, OUTER_RADIUS / 3, palette.inner);
    }

    template <typename Canvas>
    void DrawAircraftInfo(Canvas& canvas, int x, int y, const AircraftSnapshot& ac, int infoLineHeight)
    {
        const LabelPlacement pos = ComputeLabelPlacement(x, y, infoLineHeight);
        canvas.SetTextAlign(pos.align);

        char buf[24];
        canvas.DrawText(ac.callsign, pos.textX, pos.baseY);

        std::snprintf(buf, sizeof(buf), "%.0fm/s", ac.velocity);
        canvas.DrawText(buf, pos.textX, pos.baseY + infoLineHeight);

        std::snprintf(buf, sizeof(buf), "%.0fm", ac.baroAltitude);
        canvas.DrawText(buf, pos.textX, pos.baseY + infoLineHeight * 2);
    }

    template <typename Canvas>
    void DrawAircraftTriangle(Canvas& canvas, int x, int y, const AircraftSnapshot& ac, uint16_t colour)
    {
        const float dx = ac.headingSin;
        const float dy = -ac.headingCos;
        const float px = -dy;
        const float py = dx;

        constexpr float TRIANGLE_LENGTH = 12.0f;
        constexpr float TRIANGLE_WIDTH = 6.0f;

        const int tipX = static_cast<int>(x + dx * TRIANGLE_LENGTH);
        const int tipY = static_cast<int>(y + dy * TRIANGLE_LENGTH);
        const int leftX = static_cast<int>(x - dx * TRIANGLE_LENGTH * 0.5f + px * TRIANGLE_WIDTH * 0.5f);
        const int leftY = static_cast<int>(y - dy * TRIANGLE_LENGTH * 0.5f + py * TRIANGLE_WIDTH * 0.5f);
        const int rightX = static_cast<int>(x - dx * TRIANGLE_LENGTH * 0.5f - px * TRIANGLE_WIDTH * 0.5f);
        const int rightY = static_cast<int>(y - dy * TRIANGLE_LENGTH * 0.5f - py * TRIANGLE_WIDTH * 0.5f);

        canvas.FillTriangle(tipX, tipY, leftX, leftY, rightX, rightY, colour);
    }

    template <typename Canvas>
    void RenderRadarFrame(
        Canvas& canvas,
        const RadarViewConfig& config,
        const std::vector<AircraftSnapshot>& aircraft,
        bool fetchHealthy,
        unsigned long now,
        int infoLineHeight)
    {
        const Palette palette = GetPalette(fetchHealthy);

        canvas.Clear(0);

        if (config.showScanline)
            DrawRadarSweep(canvas, now, palette);

        DrawRadarCircles(canvas, palette);

        if (!aircraft.empty()) {
            const float cosRefLat = static_cast<float>(ComputeCosRefLat(config.latitude));

            if (config.showInfoText)
                canvas.SetTextColor(palette.text);

            for (const auto& ac : aircraft) {
                auto [x, y] = ProjectCoordinateToScreen(ac.lat, ac.lon, config, cosRefLat);

                if (!IsInsideRadar(x, y))
                    continue;

                if (config.showInfoText)
                    DrawAircraftInfo(canvas, x, y, ac, infoLineHeight);

                if (config.showTriangles)
                    DrawAircraftTriangle(canvas, x, y, ac, palette.blip);
                else
                    canvas.FillCircle(x, y, 6, palette.blip);
            }
        }

        canvas.Present();
    }
}
