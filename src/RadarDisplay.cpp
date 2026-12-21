#include "RadarDisplay.h"

namespace
{
    struct SpriteCanvas {
        LGFX_Sprite& sprite;

        void Clear(uint16_t colour) { sprite.fillScreen(colour); }

        void FillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t colour)
        {
            sprite.fillTriangle(x0, y0, x1, y1, x2, y2, colour);
        }

        void DrawLine(int x0, int y0, int x1, int y1, uint16_t colour)
        {
            sprite.drawLine(x0, y0, x1, y1, colour);
        }

        void DrawCircle(int x, int y, int r, uint16_t colour)
        {
            sprite.drawCircle(x, y, r, colour);
        }

        void FillCircle(int x, int y, int r, uint16_t colour)
        {
            sprite.fillCircle(x, y, r, colour);
        }

        void FillRoundRect(int x, int y, int w, int h, int r, uint16_t colour)
        {
            sprite.fillRoundRect(x, y, w, h, r, colour);
        }

        void DrawRoundRect(int x, int y, int w, int h, int r, uint16_t colour)
        {
            sprite.drawRoundRect(x, y, w, h, r, colour);
        }

        void SetTextColor(uint16_t colour)
        {
            sprite.setTextColor(colour);
        }

        void SetTextSize(int size)
        {
            sprite.setTextSize(static_cast<float>(size));
        }

        void SetTextAlign(radar::TextAlign align)
        {
            switch (align) {
                case radar::TextAlign::TopRight:
                    sprite.setTextDatum(textdatum_t::top_right);
                    break;
                case radar::TextAlign::TopCenter:
                    sprite.setTextDatum(textdatum_t::top_center);
                    break;
                case radar::TextAlign::TopLeft:
                default:
                    sprite.setTextDatum(textdatum_t::top_left);
                    break;
            }
        }

        void DrawText(const char* text, int x, int y)
        {
            sprite.drawString(text, x, y);
        }

        void Present()
        {
            sprite.pushSprite(0, 0);
        }
    };
}

RadarDisplay::RadarDisplay()
    : backbuffer(&tft)
{
}

bool RadarDisplay::Initialise()
{
    const bool ok = tft.init();

    // 16-bit RGB565 in PSRAM: matches Panel_RGB natively (no per-pixel 8->16 conversion
    // during pushSprite) and provides 64 green levels for smooth radar sweep gradients.
    backbuffer.setColorDepth(16);
    backbuffer.setPsram(true);
    backbuffer.createSprite(SCREEN_SIZE, SCREEN_SIZE);
    backbuffer.setTextSize(2);
    infoLineHeight = backbuffer.fontHeight() + 3;

    return ok;
}

void RadarDisplay::ShowConnectingScreen()
{
    tft.fillScreen(lgfx::color565(0, 0, 0));
    tft.setTextSize(2);
    tft.setTextColor(lgfx::color565(0, 255, 0));
    tft.drawCentreString("Connecting to WiFi...", SCREEN_SIZE / 2, SCREEN_SIZE / 2);
}

void RadarDisplay::ShowSetupApScreen(const char* apName)
{
    tft.fillScreen(lgfx::color565(0, 0, 0));
    tft.setTextSize(2);
    tft.setTextColor(lgfx::color565(0, 255, 0));

    const int lineHeight = tft.fontHeight() + 20;
    tft.drawCenterString("- SETUP -", SCREEN_SIZE / 2, SCREEN_SIZE / 2 - lineHeight);
    tft.drawCentreString("Connect to this WiFi hotspot:", SCREEN_SIZE / 2, SCREEN_SIZE / 2);
    tft.drawCenterString(apName, SCREEN_SIZE / 2, SCREEN_SIZE / 2 + lineHeight);
}

bool RadarDisplay::ReadTouch(int& x, int& y)
{
    int32_t tx = 0;
    int32_t ty = 0;
    if (!tft.getTouch(&tx, &ty))
        return false;

    x = static_cast<int>(tx);
    y = static_cast<int>(ty);
    return true;
}

void RadarDisplay::RenderFrame(
    const radar::RadarViewConfig& config,
    const std::vector<radar::AircraftSnapshot>& aircraft,
    bool fetchHealthy,
    unsigned long now)
{
    backbuffer.setTextSize(2);
    SpriteCanvas canvas{ backbuffer };
    radar::RenderRadarFrame(canvas, config, aircraft, fetchHealthy, now, infoLineHeight);
}

void RadarDisplay::RenderPlaneCard(
    const radar::RadarViewConfig& config,
    const radar::AircraftSnapshot& aircraft,
    bool fetchHealthy,
    bool signalLost)
{
    SpriteCanvas canvas{ backbuffer };
    radar::RenderPlaneCard(canvas, config, aircraft, fetchHealthy, signalLost);
}
