#pragma once

#include <stdint.h>
#include <vector>

#include <LovyanGFX.hpp>

// Parametric Vitruvian Man renderer optimized for ESP32-S3 RGB LCD.
//
// At boot, the embedded SVG is parsed once with NanoSVG and split into:
//   1. A static backdrop (white + Vitruvian circle), baked once into a 480x480
//      PSRAM sprite.
//   2. Four articulated limb groups (right/left arm/leg), rotated and
//      rasterized directly into the target RGB565 buffer with fast fixed-point
//      Xiaolin Wu anti-aliased lines and scanline fills.
//   3. A static foreground (torso + head), baked once into a tight-cropped
//      internal-SRAM sprite with clean white-blended AA edges and blitted over
//      the limbs to preserve SVG z-order at the shoulder/hip joints.
//
// Per-limb dirty rectangles are tracked so only the changed regions are
// restored from the backdrop and pushed to the display framebuffer.
class VitruveFigure
{
public:
    enum LimbId : uint8_t
    {
        LIMB_RIGHT_ARM = 0,
        LIMB_LEFT_ARM,
        LIMB_RIGHT_LEG,
        LIMB_LEFT_LEG,
        LIMB_COUNT
    };

    struct DirtyRect
    {
        int16_t x = 0;
        int16_t y = 0;
        int16_t w = 0;
        int16_t h = 0;
        bool empty() const { return w <= 0 || h <= 0; }
    };

    // Parses the SVG and bakes the static backdrop and foreground caches.
    // Returns false if parsing or cache allocation failed. Call once at boot.
    bool begin();

    // Limb rotation in degrees, SVG rotate() convention (clockwise, y-down),
    // around the limb's pivot from its data-pivot attribute.
    void setLimbAngle(LimbId limb, float degrees);

    // Sets the paper/background color (native unswapped RGB565), re-bakes the
    // static backdrop and foreground caches, and marks the full frame dirty.
    void setBackgroundColor(uint16_t color565);

    uint16_t backgroundColor() const { return bgColor565_; }

    // Returns true if any limb angle or background color changed since the last
    // render() (or if the figure has not been rendered yet).
    bool isDirty() const { return dirty_; }

    // Renders the updated figure into `target` (must be 480x480 16-bit RGB565
    // sprite) and appends the screen-space dirty rectangles that need to be
    // pushed to the display into `outDirty` (up to LIMB_COUNT rects, or 1 full
    // screen rect on the first frame).
    void render(lgfx::LGFX_Sprite& target, std::vector<DirtyRect>& outDirty);

private:
    struct LimbPoly
    {
        bool fill;
        bool closed;
        uint16_t color;          // native RGB565 (unswapped)
        float radius;
        std::vector<float> xy;   // viewBox coordinates (base pose, pre-rotation)
    };

    struct StaticPoly
    {
        bool fill;
        bool closed;
        uint16_t color;
        float radius;
        std::vector<int32_t> xy;
    };

    struct Limb
    {
        float pivotX = 0.0f;
        float pivotY = 0.0f;
        float angle = 0.0f;
        float renderedAngle = 0.0f;
        DirtyRect prevBounds{};
        std::vector<LimbPoly> polys;
    };

    Limb limbs_[LIMB_COUNT];
    std::vector<StaticPoly> bgPolys_;
    std::vector<StaticPoly> fgPolys_;
    std::vector<int32_t> scratch_;    // rotated limb points (screen coords)
    std::vector<int32_t> crossings_;  // scanline fill edge crossings

    // Pre-rendered static caches
    lgfx::LGFX_Sprite bgSprite_;      // 480x480 in PSRAM (paper + circle)
    lgfx::LGFX_Sprite fgSprite_;      // tight torso+head crop in internal SRAM
    struct RowSpan { int16_t x0; int16_t x1; };
    std::vector<RowSpan> fgSpans_;    // per-row opaque [x0, x1] in fgSprite_
    int16_t fgX_ = 0;
    int16_t fgY_ = 0;
    int16_t fgW_ = 0;
    int16_t fgH_ = 0;

    uint16_t bgColor565_ = 0xFFFFu;   // native RGB565 (unswapped)
    bool initialized_ = false;
    bool dirty_ = true;

    void bakeStaticLayers();

    void drawPolyFast(uint16_t* buf, int32_t bufW, int32_t bufH,
                      const int32_t* xy, size_t count,
                      bool fill, bool closed, uint16_t color565);
    void fillScanlineFast(uint16_t* buf, int32_t bufW, int32_t bufH,
                          const int32_t* xy, size_t count, uint16_t color565);
    static void drawWuLine565(uint16_t* buf, int32_t bufW, int32_t bufH,
                              int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                              uint16_t color565);
    void restoreRect(uint16_t* dst, const uint16_t* src, const DirtyRect& r);
    void blitForeground(uint16_t* dst);
};
