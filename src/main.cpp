#include <Arduino.h>
#include <WiFiManager.h>
#include <vector>
#include "LGFX.h"
#include "WiFiManagerHelpers.h"
#include "ApiServer.h"
#include "figure.h"

// Optional hard-coded Wi-Fi credentials. Leave both blank to skip pre-baking them and use the setup hotspot instead.
const char* preconfiguredWifiSsid = "";
const char* preconfiguredWifiPassword = "";

constexpr int SCREEN_SIZE = 480;

// Tap cycles: white -> 5 soft pastel colors -> white.
constexpr uint16_t kBackgroundPalette[] = {
    lgfx::color565(255, 255, 255), // White
    lgfx::color565(245, 192, 198), // Soft pink
    lgfx::color565(184, 230, 204), // Soft mint
    lgfx::color565(186, 218, 244), // Soft sky blue
    lgfx::color565(214, 192, 228), // Soft lavender
    lgfx::color565(250, 230, 174), // Soft buttercream
};
constexpr size_t kBackgroundPaletteSize = sizeof(kBackgroundPalette) / sizeof(kBackgroundPalette[0]);
constexpr uint32_t kTouchPollIntervalMs = 20;
constexpr uint32_t kTapDebounceMs = 200;

LGFX display;
static LGFX_Sprite sprite(&display);
static VitruveFigure figure;
static std::vector<VitruveFigure::DirtyRect> dirtyRects;

WiFiManager wm;
ApiServer apiServer;

void setup()
{
    Serial.begin(115200);

    // Initialise LGFX + screen (TCA9554 expander reset, ST7701 RGB panel init, backlight)
    display.init();

    // Parse the embedded SVG and bake the static backdrop/foreground caches
    // early, before WiFi takes its share of the internal heap.
    if (!figure.begin())
        Serial.println("SVG parse failed");

    // Establish WiFi connection
    display.fillScreen(lgfx::color888(0, 0, 0));
    display.setTextSize(2);
    display.setTextColor(lgfx::color888(0, 255, 0));
    display.drawCentreString("Connecting to WiFi...", SCREEN_SIZE / 2, SCREEN_SIZE / 2);

    WiFiManagerHelpers::ConfigureWiFiManager(wm, display);

    WiFi.setHostname("vitruve");

    if (strlen(preconfiguredWifiSsid) > 0) {
        WiFi.begin(preconfiguredWifiSsid, preconfiguredWifiPassword);
        WiFi.waitForConnectResult();
    }

    wm.autoConnect(WiFiManagerHelpers::WiFiManagerName);

    // Begin API server once WiFi is up
    apiServer.Initialise();

    // Off-screen working buffer: 480x480 RGB565 (~450 KB), allocated in octal PSRAM.
    sprite.setColorDepth(16);
    sprite.setPsram(true);
    if (sprite.createSprite(SCREEN_SIZE, SCREEN_SIZE) == nullptr)
    {
        Serial.println("Failed to allocate 480x480 sprite");
        while (true)
            delay(1000);
    }
    dirtyRects.reserve(VitruveFigure::LIMB_COUNT);
}

void loop()
{
    apiServer.HandleClient();

    static float t = 0.0f;
    static uint32_t lastFrameMs = millis();
    static uint32_t frames = 0, started = millis();
    static uint32_t sumRenderUs = 0, sumPushUs = 0;

    const uint32_t nowMs = millis();
    const float dt = (nowMs - lastFrameMs) * 0.001f;
    lastFrameMs = nowMs;

    // Poll touchscreen for taps and cycle background color.
    static uint32_t lastTouchPollMs = 0;
    static uint32_t lastTapMs = 0;
    static bool wasTouched = false;
    static size_t bgColorIndex = 0;

    if (nowMs - lastTouchPollMs >= kTouchPollIntervalMs)
    {
        lastTouchPollMs = nowMs;
        int32_t tx = 0, ty = 0;
        const bool touched = display.getTouch(&tx, &ty);
        if (touched && !wasTouched && (nowMs - lastTapMs >= kTapDebounceMs))
        {
            lastTapMs = nowMs;
            bgColorIndex = (bgColorIndex + 1) % kBackgroundPaletteSize;
            figure.setBackgroundColor(kBackgroundPalette[bgColorIndex]);
        }
        wasTouched = touched;
    }

    const ApiServer::LimbCommand& cmd = apiServer.GetLimbCommand();
    if (cmd.manualMode)
    {
        // Limbs are configured through the API; automatic animation stops.
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_ARM, cmd.leftArm);
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_ARM, cmd.rightArm);
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_LEG, cmd.leftLeg);
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_LEG, cmd.rightLeg);
        if (!figure.isDirty())
        {
            delay(1);
            return;
        }
    }
    else
    {
        t += dt * 1.2f;
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_ARM, 28.0f * sinf(t));
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_ARM, 28.0f * sinf(t + 1.2f));
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_LEG, 16.0f * sinf(t + 2.4f));
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_LEG, 16.0f * sinf(t + 3.6f));
    }

    const uint32_t t0 = micros();
    figure.render(sprite, dirtyRects);
    const uint32_t t1 = micros();

    if (!dirtyRects.empty())
    {
        display.startWrite();
        for (const auto& r : dirtyRects)
        {
            display.setClipRect(r.x, r.y, r.w, r.h);
            sprite.pushSprite(0, 0);
        }
        display.clearClipRect();
        display.endWrite();
    }
    const uint32_t t2 = micros();

    sumRenderUs += (t1 - t0);
    sumPushUs += (t2 - t1);

    if (++frames == 100)
    {
        Serial.printf("avg frame: %.1f ms (render: %.1f ms, push: %.1f ms) | freeHeap=%u freePsram=%u\n",
                      (millis() - started) / 100.0f,
                      sumRenderUs / 100000.0f,
                      sumPushUs / 100000.0f,
                      ESP.getFreeHeap(),
                      ESP.getFreePsram());
        frames = 0;
        sumRenderUs = 0;
        sumPushUs = 0;
        started = millis();
    }
}
