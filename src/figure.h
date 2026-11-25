#pragma once

#include <vector>

#include <LovyanGFX.hpp>

// Parametric Vitruvian Man renderer.
//
// The embedded SVG is parsed once at boot with NanoSVG (parser only, the
// scanline rasterizer is not used). Shapes are flattened into polylines and
// redrawn each frame with LovyanGFX primitives. The four limb groups
// (right/left arm/leg, tagged with data-pivot in the SVG) are extracted into
// separate documents at parse time so each limb can be re-rotated around its
// pivot at runtime.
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

    // Parses and flattens the SVG. Returns false if the static geometry
    // could not be parsed. Call once at boot.
    bool begin();

    // Limb rotation in degrees, SVG rotate() convention (clockwise, y-down),
    // around the limb's pivot from its data-pivot attribute.
    void setLimbAngle(LimbId limb, float degrees);

    // Redraws the whole figure into the target sprite.
    void render(lgfx::LGFX_Sprite& target);

private:
    struct StaticPoly
    {
        bool fill;
        bool closed;
        uint16_t color;          // RGB565
        float radius;            // stroke half-width, screen px (strokes only)
        std::vector<int32_t> xy; // screen coordinates
    };
    struct LimbPoly
    {
        bool fill;
        bool closed;
        uint16_t color;
        float radius;
        std::vector<float> xy; // viewBox coordinates (base pose, pre-rotation)
    };
    struct Limb
    {
        float pivotX = 0.0f;
        float pivotY = 0.0f;
        float angle = 0.0f;
        std::vector<LimbPoly> polys;
    };

    std::vector<StaticPoly> staticPolys_;
    Limb limbs_[LIMB_COUNT];
    std::vector<int32_t> scratch_;    // rotated limb points
    std::vector<int32_t> crossings_;  // scanline fill edge crossings

    void drawPoly(lgfx::LGFX_Sprite& target, const int32_t* xy, size_t count,
                  bool fill, bool closed, uint16_t color, float radius);
    void fillScanline(lgfx::LGFX_Sprite& target, const int32_t* xy, size_t count,
                      uint16_t color);
};
