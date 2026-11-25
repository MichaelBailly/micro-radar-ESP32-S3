#include "figure.h"

#include <algorithm>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#define NANOSVG_IMPLEMENTATION
#define NANOSVG_ALL_COLOR_KEYWORDS
#include "nanosvg.h"

#include "vitruve_svg.h"

namespace
{
constexpr int kScreenSize = 480;
constexpr float kScale = static_cast<float>(kScreenSize) / 800.0f; // viewBox -> screen
constexpr float kFlatTol = 0.8f;                                   // bezier flatness, viewBox units (~0.48 px)
constexpr float kMinStrokeRadius = 0.6f;                           // minimum stroke half-width, screen px

// Intermediate flattened polyline in viewBox coordinates. `id` is the shape's
// own id or, when it has none, the id of its enclosing group (NanoSVG inherits
// group ids) — that is how limb shapes are recognised.
struct FlatPoly
{
    char id[64];
    bool fill;
    bool closed;
    uint16_t color;
    float radius;
    std::vector<float> xy;
};

// NanoSVG packs paint colors as 0xAABBGGRR; alpha comes from fill/stroke
// opacity. Blend against the white canvas (group opacities are already
// folded into shape->opacity by NanoSVG's attribute stack).
uint16_t toColor565(uint32_t abgr, float opacity)
{
    const float a = ((abgr >> 24) & 0xFF) / 255.0f * opacity;
    const int r = 255 + (int)(((int)(abgr & 0xFF) - 255) * a);
    const int g = 255 + (int)(((int)((abgr >> 8) & 0xFF) - 255) * a);
    const int b = 255 + (int)(((int)((abgr >> 16) & 0xFF) - 255) * a);
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

float distToChord(float px, float py, float ax, float ay, float bx, float by)
{
    const float dx = bx - ax, dy = by - ay;
    const float len = sqrtf(dx * dx + dy * dy);
    if (len < 1e-6f)
        return sqrtf((px - ax) * (px - ax) + (py - ay) * (py - ay));
    return fabsf(dy * px - dx * py + bx * ay - by * ax) / len;
}

void flattenCubic(std::vector<float>& out, float x0, float y0, float x1, float y1,
                  float x2, float y2, float x3, float y3, int depth)
{
    if (depth >= 6 ||
        distToChord(x1, y1, x0, y0, x3, y3) + distToChord(x2, y2, x0, y0, x3, y3) < kFlatTol)
    {
        out.push_back(x3);
        out.push_back(y3);
        return;
    }
    const float x01 = (x0 + x1) * 0.5f, y01 = (y0 + y1) * 0.5f;
    const float x12 = (x1 + x2) * 0.5f, y12 = (y1 + y2) * 0.5f;
    const float x23 = (x2 + x3) * 0.5f, y23 = (y2 + y3) * 0.5f;
    const float x012 = (x01 + x12) * 0.5f, y012 = (y01 + y12) * 0.5f;
    const float x123 = (x12 + x23) * 0.5f, y123 = (y12 + y23) * 0.5f;
    const float xm = (x012 + x123) * 0.5f, ym = (y012 + y123) * 0.5f;
    flattenCubic(out, x0, y0, x01, y01, x012, y012, xm, ym, depth + 1);
    flattenCubic(out, xm, ym, x123, y123, x23, y23, x3, y3, depth + 1);
}

void flattenPath(const NSVGpath* path, std::vector<float>& out)
{
    out.clear();
    out.push_back(path->pts[0]);
    out.push_back(path->pts[1]);
    for (int i = 0; i + 3 < path->npts; i += 3)
    {
        const float* c = &path->pts[i * 2];
        flattenCubic(out, c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], 0);
    }
}

void collectShapes(const NSVGimage* img, std::vector<FlatPoly>& out)
{
    std::vector<float> pts;
    for (const NSVGshape* shape = img->shapes; shape; shape = shape->next)
    {
        if (!(shape->flags & NSVG_FLAGS_VISIBLE) || shape->opacity <= 0.0f)
            continue;
        const bool doFill = shape->fill.type == NSVG_PAINT_COLOR && (shape->fill.color >> 24) > 0;
        const bool doStroke = shape->stroke.type == NSVG_PAINT_COLOR &&
                              (shape->stroke.color >> 24) > 0 && shape->strokeWidth > 0.0f;
        if (!doFill && !doStroke)
            continue;
        for (const NSVGpath* path = shape->paths; path; path = path->next)
        {
            if (path->npts < 4)
                continue;
            flattenPath(path, pts);
            if (pts.size() < 4)
                continue;
            if (doFill)
            {
                FlatPoly p{{}, true, true, toColor565(shape->fill.color, shape->opacity), 0.0f, pts};
                strncpy(p.id, shape->id, sizeof(p.id) - 1);
                out.push_back(std::move(p));
            }
            if (doStroke)
            {
                const float r = std::max(kMinStrokeRadius, shape->strokeWidth * kScale * 0.5f);
                FlatPoly p{{}, false, path->closed != 0,
                           toColor565(shape->stroke.color, shape->opacity), r, pts};
                strncpy(p.id, shape->id, sizeof(p.id) - 1);
                out.push_back(std::move(p));
            }
        }
    }
}

// Reads the data-pivot="x,y" attribute of the <g id="..."> element straight
// from the embedded document (NanoSVG drops data-* attributes). Read-only:
// the string lives in flash, no copy is needed.
void findPivot(const char* svg, const char* id, float& px, float& py)
{
    px = 400.0f;
    py = 400.0f;
    char needle[40];
    snprintf(needle, sizeof(needle), "<g id=\"%s\"", id);
    const char* g = strstr(svg, needle);
    if (!g)
        return;
    const char* gt = strchr(g, '>');
    const char* pivot = strstr(g, "data-pivot=\"");
    if (!pivot || (gt && pivot > gt))
        return;
    px = strtof(pivot + strlen("data-pivot=\""), nullptr);
    const char* comma = strchr(pivot, ',');
    if (comma)
        py = strtof(comma + 1, nullptr);
}

NSVGimage* parseDoc(std::string& doc)
{
    // nsvgParse() rewrites the input buffer while parsing.
    return nsvgParse(doc.data(), "px", 96.0f);
}
} // namespace

bool VitruveFigure::begin()
{
    static const char* const kLimbIds[LIMB_COUNT] = {
        "right-arm", "left-arm", "right-leg", "left-leg",
    };

    // Limb pivots live in data-pivot attributes that NanoSVG drops.
    for (int i = 0; i < LIMB_COUNT; ++i)
        findPivot(vitruve_svg, kLimbIds[i], limbs_[i].pivotX, limbs_[i].pivotY);

    // Parse the whole document in a single pass. Cutting the limb groups out
    // and running five separate parses used to fragment the heap until the
    // later parsers could no longer allocate.
    std::string doc(vitruve_svg);
    NSVGimage* img = parseDoc(doc);
    if (!img)
        return false;
    std::vector<FlatPoly> polys;
    collectShapes(img, polys);
    nsvgDelete(img);

    // Bucket the limb groups' shapes (base pose at 0 deg) per limb so each can
    // be re-rotated around its pivot at runtime; the rest is static geometry.
    for (FlatPoly& p : polys)
    {
        int limb = -1;
        for (int i = 0; i < LIMB_COUNT; ++i)
        {
            if (strcmp(p.id, kLimbIds[i]) == 0)
            {
                limb = i;
                break;
            }
        }
        if (limb >= 0)
        {
            limbs_[limb].polys.push_back(
                LimbPoly{p.fill, p.closed, p.color, p.radius, std::move(p.xy)});
        }
        else
        {
            StaticPoly sp{p.fill, p.closed, p.color, p.radius, {}};
            sp.xy.reserve(p.xy.size());
            for (float v : p.xy)
                sp.xy.push_back((int32_t)lroundf(v * kScale));
            staticPolys_.push_back(std::move(sp));
        }
    }

    for (int i = 0; i < LIMB_COUNT; ++i)
    {
        if (limbs_[i].polys.empty())
            Serial.printf("vitruve: no geometry found for limb '%s'\n", kLimbIds[i]);
    }
    return true;
}

void VitruveFigure::setLimbAngle(LimbId limb, float degrees)
{
    limbs_[limb].angle = degrees;
}

void VitruveFigure::render(lgfx::LGFX_Sprite& target)
{
    target.fillSprite(TFT_WHITE);

    for (const StaticPoly& p : staticPolys_)
        drawPoly(target, p.xy.data(), p.xy.size() / 2, p.fill, p.closed, p.color, p.radius);

    for (const Limb& limb : limbs_)
    {
        if (limb.polys.empty())
            continue;
        const float rad = limb.angle * (float)M_PI / 180.0f;
        const float cs = cosf(rad), sn = sinf(rad);
        for (const LimbPoly& p : limb.polys)
        {
            const size_t n = p.xy.size() / 2;
            scratch_.resize(n * 2);
            for (size_t i = 0; i < n; ++i)
            {
                const float dx = p.xy[i * 2] - limb.pivotX;
                const float dy = p.xy[i * 2 + 1] - limb.pivotY;
                scratch_[i * 2] = (int32_t)lroundf((dx * cs - dy * sn + limb.pivotX) * kScale);
                scratch_[i * 2 + 1] = (int32_t)lroundf((dx * sn + dy * cs + limb.pivotY) * kScale);
            }
            drawPoly(target, scratch_.data(), n, p.fill, p.closed, p.color, p.radius);
        }
    }
}

void VitruveFigure::drawPoly(lgfx::LGFX_Sprite& target, const int32_t* xy, size_t count,
                             bool fill, bool closed, uint16_t color, float radius)
{
    if (count < 2)
        return;
    if (fill)
    {
        fillScanline(target, xy, count, color);
        return;
    }
    const int32_t* p = xy;
    for (size_t i = 0; i + 1 < count; ++i, p += 2)
        target.drawWideLine(p[0], p[1], p[2], p[3], radius, color);
    if (closed && count > 2)
        target.drawWideLine(p[0], p[1], xy[0], xy[1], radius, color);
    // Plug the joints of thick polylines.
    if (radius >= 1.0f)
    {
        const int32_t r = (int32_t)(radius + 0.5f);
        for (size_t i = 0; i < count; ++i)
            target.fillCircle(xy[i * 2], xy[i * 2 + 1], r, color);
    }
}

// Even-odd scanline fill; LovyanGFX 1.2.x has no fillPolygon.
void VitruveFigure::fillScanline(lgfx::LGFX_Sprite& target, const int32_t* xy, size_t count,
                                 uint16_t color)
{
    int32_t minY = xy[1], maxY = xy[1];
    for (size_t i = 1; i < count; ++i)
    {
        minY = std::min(minY, xy[i * 2 + 1]);
        maxY = std::max(maxY, xy[i * 2 + 1]);
    }
    minY = std::max(minY, (int32_t)0);
    maxY = std::min(maxY, (int32_t)(target.height() - 1));

    for (int32_t y = minY; y <= maxY; ++y)
    {
        crossings_.clear();
        for (size_t i = 0, j = count - 1; i < count; j = i++)
        {
            const int32_t y0 = xy[j * 2 + 1], y1 = xy[i * 2 + 1];
            if ((y0 <= y) != (y1 <= y))
            {
                const int32_t x0 = xy[j * 2], x1 = xy[i * 2];
                crossings_.push_back(x0 + (int32_t)(((int64_t)(y - y0) * (x1 - x0)) / (y1 - y0)));
            }
        }
        std::sort(crossings_.begin(), crossings_.end());
        for (size_t k = 0; k + 1 < crossings_.size(); k += 2)
        {
            const int32_t w = crossings_[k + 1] - crossings_[k] + 1;
            if (w > 0)
                target.drawFastHLine(crossings_[k], y, w, color);
        }
    }
}
