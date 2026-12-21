#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "RadarRenderer.h"

namespace radar
{
    constexpr double EARTH_RADIUS_NM = 3440.065;
    constexpr float METERS_TO_FEET = 3.2808399f;
    constexpr float MPS_TO_KNOTS = 1.9438445f;
    constexpr float MPS_TO_FPM = 196.8503937f;
    constexpr unsigned long TAP_DEBOUNCE_MS = 200;

    struct PlaneCardPalette {
        uint16_t bg;
        uint16_t tileBg;
        uint16_t tileBorder;
        uint16_t divider;
        uint16_t textPrimary;
        uint16_t textSecondary;
        uint16_t accentCyan;
        uint16_t accentAmber;
        uint16_t climbGreen;
        uint16_t descentOrange;
        uint16_t alertRed;
        uint16_t ringLive;
        uint16_t ringStale;
        uint16_t ringLost;
    };

    inline PlaneCardPalette GetPlaneCardPalette()
    {
        return {
            Color565(10, 14, 24),    // bg: deep midnight navy
            Color565(20, 28, 44),    // tileBg
            Color565(42, 58, 84),    // tileBorder
            Color565(36, 50, 74),    // divider
            Color565(248, 250, 252), // textPrimary: crisp white
            Color565(138, 158, 186), // textSecondary: cool slate
            Color565(56, 210, 255),  // accentCyan
            Color565(255, 190, 50),  // accentAmber
            Color565(50, 225, 130),  // climbGreen
            Color565(255, 130, 60),  // descentOrange
            Color565(210, 45, 55),   // alertRed
            Color565(40, 150, 195),  // ringLive
            Color565(200, 150, 40),  // ringStale
            Color565(210, 45, 55)    // ringLost
        };
    }

    inline long MetersToFeet(float meters)
    {
        return std::lround(meters * METERS_TO_FEET);
    }

    inline long MetersPerSecToKnots(float mps)
    {
        return std::lround(mps * MPS_TO_KNOTS);
    }

    inline long MetersPerSecToFeetPerMin(float mps)
    {
        return std::lround(mps * MPS_TO_FPM);
    }

    inline float ComputeDistanceNm(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg)
    {
        const double dLat = (lat2Deg - lat1Deg) * static_cast<double>(DEG_TO_RAD_F);
        const double dLon = (lon2Deg - lon1Deg) * static_cast<double>(DEG_TO_RAD_F);
        const double lat1 = lat1Deg * static_cast<double>(DEG_TO_RAD_F);
        const double lat2 = lat2Deg * static_cast<double>(DEG_TO_RAD_F);

        const double sinHalfLat = std::sin(dLat * 0.5);
        const double sinHalfLon = std::sin(dLon * 0.5);
        const double a = sinHalfLat * sinHalfLat
            + std::cos(lat1) * std::cos(lat2) * sinHalfLon * sinHalfLon;
        const double clamped = std::min(1.0, std::max(0.0, a));
        const double c = 2.0 * std::atan2(std::sqrt(clamped), std::sqrt(1.0 - clamped));

        return static_cast<float>(EARTH_RADIUS_NM * c);
    }

    inline int ComputeBearingDeg(double lat1Deg, double lon1Deg, double lat2Deg, double lon2Deg)
    {
        const double lat1 = lat1Deg * static_cast<double>(DEG_TO_RAD_F);
        const double lat2 = lat2Deg * static_cast<double>(DEG_TO_RAD_F);
        const double dLon = (lon2Deg - lon1Deg) * static_cast<double>(DEG_TO_RAD_F);

        const double y = std::sin(dLon) * std::cos(lat2);
        const double x = std::cos(lat1) * std::sin(lat2)
            - std::sin(lat1) * std::cos(lat2) * std::cos(dLon);

        double deg = std::atan2(y, x) / static_cast<double>(DEG_TO_RAD_F);
        deg = std::fmod(deg + 360.0, 360.0);
        int rounded = static_cast<int>(std::lround(deg)) % 360;
        if (rounded < 0)
            rounded += 360;
        return rounded;
    }

    inline const char* CardinalDirection(float deg)
    {
        static constexpr const char* DIRS[8] = {
            "N", "NE", "E", "SE", "S", "SW", "W", "NW"
        };
        float norm = std::fmod(deg, 360.0f);
        if (norm < 0.0f)
            norm += 360.0f;
        const int idx = static_cast<int>(std::floor((norm + 22.5f) / 45.0f)) & 7;
        return DIRS[idx];
    }

    inline const char* CategoryName(int category)
    {
        switch (category) {
            case 2:  return "LIGHT";
            case 3:  return "SMALL";
            case 4:  return "LARGE";
            case 5:  return "HIGH VORTEX";
            case 6:  return "HEAVY";
            case 7:  return "HIGH PERF";
            case 8:  return "ROTORCRAFT";
            case 9:  return "GLIDER";
            case 10: return "LIGHTER-AIR";
            case 11: return "SKYDIVER";
            case 12: return "ULTRALIGHT";
            case 14: return "UAV";
            case 15: return "SPACE";
            case 16: return "EMERGENCY";
            case 17: return "SERVICE";
            default: return "AIRCRAFT";
        }
    }

    inline const char* PositionSourceName(int source)
    {
        switch (source) {
            case 0:  return "ADS-B";
            case 1:  return "ASTERIX";
            case 2:  return "MLAT";
            case 3:  return "FLARM";
            default: return "OTHER";
        }
    }

    inline bool IsEmergencySquawk(const char* squawk)
    {
        if (squawk == nullptr)
            return false;
        return std::strcmp(squawk, "7500") == 0
            || std::strcmp(squawk, "7600") == 0
            || std::strcmp(squawk, "7700") == 0;
    }

    inline void FormatCommaInt(long value, char* out, size_t outSize)
    {
        if (outSize == 0)
            return;

        const bool neg = value < 0;
        const unsigned long absVal = neg
            ? static_cast<unsigned long>(-(value + 1)) + 1UL
            : static_cast<unsigned long>(value);

        char digits[24];
        const int len = std::snprintf(digits, sizeof(digits), "%lu", absVal);
        if (len <= 0) {
            out[0] = '\0';
            return;
        }

        char tmp[32];
        size_t pos = 0;
        if (neg && pos + 1 < sizeof(tmp))
            tmp[pos++] = '-';

        for (int i = 0; i < len && pos + 1 < sizeof(tmp); ++i) {
            const int remaining = len - i;
            if (i > 0 && (remaining % 3) == 0 && pos + 1 < sizeof(tmp))
                tmp[pos++] = ',';
            tmp[pos++] = digits[i];
        }
        tmp[pos] = '\0';

        const size_t copyLen = std::min(pos, outSize - 1);
        std::memcpy(out, tmp, copyLen);
        out[copyLen] = '\0';
    }

    inline void ToUpperCopy(const char* src, char* dst, size_t dstSize)
    {
        if (dstSize == 0)
            return;
        if (src == nullptr) {
            dst[0] = '\0';
            return;
        }
        size_t i = 0;
        for (; src[i] != '\0' && i + 1 < dstSize; ++i) {
            dst[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(src[i])));
        }
        dst[i] = '\0';
    }

    class PlaneCardController
    {
    public:
        void Update(
            bool touchDown,
            int touchX,
            int touchY,
            const RadarViewConfig& config,
            const std::vector<AircraftSnapshot>& aircraft,
            unsigned long now)
        {
            // Keep selected aircraft data live while the card is open
            if (cardOpen) {
                bool found = false;
                for (const auto& ac : aircraft) {
                    if (MatchesSelected(ac)) {
                        selected = ac;
                        found = true;
                        break;
                    }
                }
                signalLost = !found;
            }

            // Rising-edge tap detection with debounce
            const bool tapEdge = touchDown && !wasTouching;
            wasTouching = touchDown;

            if (!tapEdge)
                return;

            if (hasLastTap && (now - lastTapMs) < TAP_DEBOUNCE_MS)
                return;

            lastTapMs = now;
            hasLastTap = true;

            if (cardOpen) {
                Close();
                return;
            }

            const int hitIdx = FindTappedAircraft(touchX, touchY, config, aircraft);
            if (hitIdx >= 0) {
                selected = aircraft[static_cast<size_t>(hitIdx)];
                cardOpen = true;
                signalLost = false;
            }
        }

        void Close()
        {
            cardOpen = false;
            signalLost = false;
        }

        bool IsCardOpen() const { return cardOpen; }
        bool IsSignalLost() const { return signalLost; }
        const AircraftSnapshot& SelectedAircraft() const { return selected; }

    private:
        bool MatchesSelected(const AircraftSnapshot& ac) const
        {
            if (selected.icao24[0] != '\0' && ac.icao24[0] != '\0')
                return std::strcmp(selected.icao24, ac.icao24) == 0;
            if (selected.callsign[0] != '\0' && ac.callsign[0] != '\0')
                return std::strcmp(selected.callsign, ac.callsign) == 0;
            return false;
        }

        bool cardOpen = false;
        bool signalLost = false;
        bool wasTouching = false;
        bool hasLastTap = false;
        unsigned long lastTapMs = 0;
        AircraftSnapshot selected{};
    };

    template <typename Canvas>
    void DrawHeadingArrow(Canvas& canvas, int cx, int cy, float headingSin, float headingCos, uint16_t colour)
    {
        const float dx = headingSin;
        const float dy = -headingCos;
        const float px = -dy;
        const float py = dx;

        constexpr float LEN = 13.0f;
        constexpr float WID = 8.0f;

        const int tipX = static_cast<int>(std::lround(cx + dx * LEN));
        const int tipY = static_cast<int>(std::lround(cy + dy * LEN));
        const int leftX = static_cast<int>(std::lround(cx - dx * LEN * 0.6f + px * WID * 0.5f));
        const int leftY = static_cast<int>(std::lround(cy - dy * LEN * 0.6f + py * WID * 0.5f));
        const int rightX = static_cast<int>(std::lround(cx - dx * LEN * 0.6f - px * WID * 0.5f));
        const int rightY = static_cast<int>(std::lround(cy - dy * LEN * 0.6f - py * WID * 0.5f));

        canvas.FillTriangle(tipX, tipY, leftX, leftY, rightX, rightY, colour);
    }

    template <typename Canvas>
    void RenderPlaneCard(
        Canvas& canvas,
        const RadarViewConfig& config,
        const AircraftSnapshot& ac,
        bool fetchHealthy,
        bool signalLost)
    {
        const PlaneCardPalette pal = GetPlaneCardPalette();
        canvas.Clear(pal.bg);

        // Outer circular bezel ring reflecting live/stale/lost status
        const uint16_t ringColor = signalLost
            ? pal.ringLost
            : (fetchHealthy ? pal.ringLive : pal.ringStale);
        canvas.DrawCircle(CENTRE, CENTRE, OUTER_RADIUS - 1, ringColor);
        canvas.DrawCircle(CENTRE, CENTRE, OUTER_RADIUS - 2, ringColor);

        // 1. Top status pill (signal lost / feed stale / aircraft category)
        constexpr int PILL_W = 176;
        constexpr int PILL_H = 26;
        constexpr int PILL_X = CENTRE - (PILL_W / 2);
        constexpr int PILL_Y = 24;

        canvas.SetTextAlign(TextAlign::TopCenter);
        canvas.SetTextSize(2);
        if (signalLost) {
            canvas.FillRoundRect(PILL_X, PILL_Y, PILL_W, PILL_H, 13, pal.alertRed);
            canvas.SetTextColor(pal.textPrimary);
            canvas.DrawText("SIGNAL LOST", CENTRE, PILL_Y + 5);
        } else if (!fetchHealthy) {
            canvas.FillRoundRect(PILL_X, PILL_Y, PILL_W, PILL_H, 13, pal.accentAmber);
            canvas.SetTextColor(pal.bg);
            canvas.DrawText("FEED STALE", CENTRE, PILL_Y + 5);
        } else {
            canvas.FillRoundRect(PILL_X, PILL_Y, PILL_W, PILL_H, 13, pal.tileBg);
            canvas.DrawRoundRect(PILL_X, PILL_Y, PILL_W, PILL_H, 13, pal.accentCyan);
            canvas.SetTextColor(pal.accentCyan);
            canvas.DrawText(CategoryName(ac.category), CENTRE, PILL_Y + 5);
        }

        // 2. Callsign + origin country header
        char upperIcao[8];
        ToUpperCopy(ac.icao24, upperIcao, sizeof(upperIcao));

        const char* title = ac.callsign[0] != '\0'
            ? ac.callsign
            : (upperIcao[0] != '\0' ? upperIcao : "UNKNOWN");

        canvas.SetTextSize(4);
        canvas.SetTextColor(pal.textPrimary);
        canvas.DrawText(title, CENTRE, 64);

        char countryBuf[28];
        if (ac.originCountry[0] != '\0') {
            const size_t countryLen = std::strlen(ac.originCountry);
            if (countryLen > 22) {
                std::memcpy(countryBuf, ac.originCountry, 19);
                std::memcpy(countryBuf + 19, "...", 4);
            } else {
                std::memcpy(countryBuf, ac.originCountry, countryLen + 1);
            }
        } else {
            std::snprintf(countryBuf, sizeof(countryBuf), "ICAO %s", upperIcao[0] ? upperIcao : "------");
        }

        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText(countryBuf, CENTRE, 108);

        // 3. Primary 2x2 telemetry tiles
        constexpr int TILE_W = 186;
        constexpr int TILE_H = 82;
        constexpr int TILE_GAP = 12;
        constexpr int TILE_X1 = CENTRE - TILE_W - (TILE_GAP / 2);
        constexpr int TILE_X2 = CENTRE + (TILE_GAP / 2);
        constexpr int TILE_Y1 = 142;
        constexpr int TILE_Y2 = TILE_Y1 + TILE_H + TILE_GAP;
        constexpr int TILE_R = 12;

        auto drawTileFrame = [&](int x, int y, const char* label) {
            canvas.FillRoundRect(x, y, TILE_W, TILE_H, TILE_R, pal.tileBg);
            canvas.DrawRoundRect(x, y, TILE_W, TILE_H, TILE_R, pal.tileBorder);
            canvas.SetTextAlign(TextAlign::TopLeft);
            canvas.SetTextSize(1);
            canvas.SetTextColor(pal.textSecondary);
            canvas.DrawText(label, x + 12, y + 10);
        };

        char numBuf[24];
        char lineBuf[32];

        // Tile 1: Altitude (baro ft + geo ft)
        drawTileFrame(TILE_X1, TILE_Y1, "ALTITUDE");
        const long baroFt = MetersToFeet(ac.baroAltitude);
        FormatCommaInt(baroFt, numBuf, sizeof(numBuf));
        std::snprintf(lineBuf, sizeof(lineBuf), "%s", numBuf);
        canvas.SetTextSize(3);
        canvas.SetTextColor(pal.accentAmber);
        canvas.DrawText(lineBuf, TILE_X1 + 12, TILE_Y1 + 26);

        const int altNumW = static_cast<int>(std::strlen(lineBuf)) * 18;
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("ft", TILE_X1 + 12 + altNumW + 4, TILE_Y1 + 33);

        const long geoFt = MetersToFeet(ac.geoAltitude);
        FormatCommaInt(geoFt, numBuf, sizeof(numBuf));
        std::snprintf(lineBuf, sizeof(lineBuf), "GEO %s ft", numBuf);
        canvas.SetTextSize(1);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText(lineBuf, TILE_X1 + 12, TILE_Y1 + 60);

        // Tile 2: Ground speed (kt) + vertical rate (fpm)
        drawTileFrame(TILE_X2, TILE_Y1, "GROUND SPEED");
        const long speedKt = MetersPerSecToKnots(ac.velocity);
        std::snprintf(lineBuf, sizeof(lineBuf), "%ld", speedKt);
        canvas.SetTextSize(3);
        canvas.SetTextColor(pal.accentCyan);
        canvas.DrawText(lineBuf, TILE_X2 + 12, TILE_Y1 + 26);

        const int spdNumW = static_cast<int>(std::strlen(lineBuf)) * 18;
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("kt", TILE_X2 + 12 + spdNumW + 4, TILE_Y1 + 33);

        const long vrateFpm = MetersPerSecToFeetPerMin(ac.verticalRate);
        uint16_t vrateColor = pal.textSecondary;
        if (vrateFpm > 100) {
            FormatCommaInt(vrateFpm, numBuf, sizeof(numBuf));
            std::snprintf(lineBuf, sizeof(lineBuf), "+%s fpm", numBuf);
            vrateColor = pal.climbGreen;
        } else if (vrateFpm < -100) {
            FormatCommaInt(vrateFpm, numBuf, sizeof(numBuf));
            std::snprintf(lineBuf, sizeof(lineBuf), "%s fpm", numBuf);
            vrateColor = pal.descentOrange;
        } else {
            std::snprintf(lineBuf, sizeof(lineBuf), "LEVEL");
        }
        canvas.SetTextSize(2);
        canvas.SetTextColor(vrateColor);
        canvas.DrawText(lineBuf, TILE_X2 + 12, TILE_Y1 + 56);

        // Tile 3: Heading (degrees + cardinal + mini compass)
        drawTileFrame(TILE_X1, TILE_Y2, "HEADING");
        int hdgDeg = static_cast<int>(std::lround(ac.trueTrack)) % 360;
        if (hdgDeg < 0)
            hdgDeg += 360;
        std::snprintf(lineBuf, sizeof(lineBuf), "%03d", hdgDeg);
        canvas.SetTextSize(3);
        canvas.SetTextColor(pal.textPrimary);
        canvas.DrawText(lineBuf, TILE_X1 + 12, TILE_Y2 + 26);
        // Crisp degree ring (avoids non-ASCII glyph issues in GLCD font)
        canvas.DrawCircle(TILE_X1 + 12 + 3 * 18 + 5, TILE_Y2 + 30, 3, pal.textPrimary);

        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.accentCyan);
        canvas.DrawText(CardinalDirection(ac.trueTrack), TILE_X1 + 12, TILE_Y2 + 56);

        const int compassX = TILE_X1 + TILE_W - 34;
        const int compassY = TILE_Y2 + 46;
        canvas.DrawCircle(compassX, compassY, 22, pal.tileBorder);
        DrawHeadingArrow(canvas, compassX, compassY, ac.headingSin, ac.headingCos, pal.accentCyan);

        // Tile 4: Distance (NM) + bearing from radar center
        drawTileFrame(TILE_X2, TILE_Y2, "DISTANCE");
        const float distNm = ComputeDistanceNm(config.latitude, config.longitude, ac.lat, ac.lon);
        if (distNm >= 100.0f)
            std::snprintf(lineBuf, sizeof(lineBuf), "%.0f", distNm);
        else
            std::snprintf(lineBuf, sizeof(lineBuf), "%.1f", distNm);

        canvas.SetTextSize(3);
        canvas.SetTextColor(pal.textPrimary);
        canvas.DrawText(lineBuf, TILE_X2 + 12, TILE_Y2 + 26);

        const int distNumW = static_cast<int>(std::strlen(lineBuf)) * 18;
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("NM", TILE_X2 + 12 + distNumW + 4, TILE_Y2 + 33);

        const int brgDeg = ComputeBearingDeg(config.latitude, config.longitude, ac.lat, ac.lon);
        std::snprintf(lineBuf, sizeof(lineBuf), "BRG %03d %s", brgDeg, CardinalDirection(static_cast<float>(brgDeg)));
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText(lineBuf, TILE_X2 + 12, TILE_Y2 + 56);

        // 4. Secondary metadata strip (SQUAWK | SOURCE | ICAO24)
        constexpr int BAR_W = 324;
        constexpr int BAR_H = 56;
        constexpr int BAR_X = CENTRE - (BAR_W / 2);
        constexpr int BAR_Y = 334;
        constexpr int COL_W = BAR_W / 3;

        canvas.FillRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, 12, pal.tileBg);
        canvas.DrawRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, 12, pal.tileBorder);
        canvas.DrawLine(BAR_X + COL_W, BAR_Y + 10, BAR_X + COL_W, BAR_Y + BAR_H - 10, pal.divider);
        canvas.DrawLine(BAR_X + COL_W * 2, BAR_Y + 10, BAR_X + COL_W * 2, BAR_Y + BAR_H - 10, pal.divider);

        canvas.SetTextAlign(TextAlign::TopCenter);

        // Column 1: Squawk
        const int col1X = BAR_X + COL_W / 2;
        canvas.SetTextSize(1);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("SQUAWK", col1X, BAR_Y + 10);
        const bool emergency = IsEmergencySquawk(ac.squawk);
        canvas.SetTextSize(2);
        canvas.SetTextColor(emergency ? pal.alertRed : pal.textPrimary);
        canvas.DrawText(ac.squawk[0] != '\0' ? ac.squawk : "----", col1X, BAR_Y + 26);

        // Column 2: Position Source
        const int col2X = BAR_X + COL_W + COL_W / 2;
        canvas.SetTextSize(1);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("SOURCE", col2X, BAR_Y + 10);
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.accentCyan);
        canvas.DrawText(PositionSourceName(ac.positionSource), col2X, BAR_Y + 26);

        // Column 3: ICAO24
        const int col3X = BAR_X + COL_W * 2 + COL_W / 2;
        canvas.SetTextSize(1);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("ICAO24", col3X, BAR_Y + 10);
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textPrimary);
        canvas.DrawText(upperIcao[0] != '\0' ? upperIcao : "------", col3X, BAR_Y + 26);

        // 5. Footer close hint
        canvas.SetTextAlign(TextAlign::TopCenter);
        canvas.SetTextSize(2);
        canvas.SetTextColor(pal.textSecondary);
        canvas.DrawText("TAP TO CLOSE", CENTRE, 412);

        canvas.Present();
    }
}
