#include <Arduino.h>
#include <WiFiManager.h>
#include "LGFX.h"
#include "WiFiManagerHelpers.h"
#include "ApiServer.h"
#include "figure.h"

// Optional hard-coded Wi-Fi credentials. Leave both blank to skip pre-baking them and use the setup hotspot instead.
const char* preconfiguredWifiSsid = "";
const char* preconfiguredWifiPassword = "";

constexpr int SCREEN_SIZE = 480;

LGFX display;
static LGFX_Sprite sprite(&display);
static VitruveFigure figure;

WiFiManager wm;
ApiServer apiServer;

void setup()
{
    Serial.begin(115200);

    // Initialise LGFX + screen (TCA9554 expander reset, ST7701 RGB panel init, backlight)
    display.init();

    // Parse the embedded SVG and flatten all geometry (NanoSVG, once). Done
    // early, before WiFi and the frame buffer take their share of the heap.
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

    // Frame buffer: 480x480 RGB565 (~450 KB), allocated in octal PSRAM.
    sprite.setColorDepth(16);
    sprite.setPsram(true);
    if (sprite.createSprite(SCREEN_SIZE, SCREEN_SIZE) == nullptr)
    {
        Serial.println("Failed to allocate 480x480 sprite");
        while (true)
            delay(1000);
    }
}

void loop()
{
    apiServer.HandleClient();

    static float t = 0.0f;
    static uint32_t frames = 0, started = millis();

    const ApiServer::LimbCommand& cmd = apiServer.GetLimbCommand();
    if (cmd.manualMode)
    {
        // Limbs are configured through the API; automatic animation stops.
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_ARM, cmd.leftArm);
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_ARM, cmd.rightArm);
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_LEG, cmd.leftLeg);
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_LEG, cmd.rightLeg);
    }
    else
    {
        t += 0.045f;
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_ARM, 28.0f * sinf(t));
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_ARM, 28.0f * sinf(t + 1.2f));
        figure.setLimbAngle(VitruveFigure::LIMB_RIGHT_LEG, 16.0f * sinf(t + 2.4f));
        figure.setLimbAngle(VitruveFigure::LIMB_LEFT_LEG, 16.0f * sinf(t + 3.6f));
    }

    figure.render(sprite);
    sprite.pushSprite(0, 0);

    if (++frames == 100)
    {
        Serial.printf("avg frame: %.1f ms\n", (millis() - started) / 100.0f);
        frames = 0;
        started = millis();
    }
}
