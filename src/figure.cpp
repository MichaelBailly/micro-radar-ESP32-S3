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

constexpr uint16_t kTranspKey565 = 0xF81Fu; // TFT_MAGENTA
constexpr uint16_t kTranspKeyRaw = static_cast<uint16_t>((kTranspKey565 >> 8) | (kTranspKey565 << 8));

struct FlatPoly
{
    char id[64];
    bool fill;
    bool closed;
    uint16_t color;
    float radius;
    std::vector<float> xy;
};

static inline uint16_t swap16(uint16_t v)
{
    return __builtin_bswap16(v);
}

// Fast 5-bit alpha blend of unswapped RGB565 foreground over byte-swapped
// RGB565 background pixel (rgb565_2Byte layout used by LovyanGFX).
static inline uint16_t blend565Swapped(uint16_t bgRaw, uint32_t fgRB, uint32_t fgG, uint32_t a)
{
    const uint16_t bg = swap16(bgRaw);
    const uint32_t ia = 32u - a;
    const uint32_t rb = (((bg & 0xF81Fu) * ia + fgRB * a) >> 5) & 0xF81Fu;
    const uint32_t g  = (((bg & 0x07E0u) * ia + fgG  * a) >> 5) & 0x07E0u;
    return swap16(static_cast<uint16_t>(rb | g));
}

// NanoSVG packs paint colors as 0xAABBGGRR; alpha comes from fill/stroke
// opacity. Blend against the white canvas.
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
        if (strcmp(shape->id, "canvas-background") == 0)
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
                snprintf(p.id, sizeof(p.id), "%s", shape->id);
                out.push_back(std::move(p));
            }
            if (doStroke)
            {
                const float r = std::max(kMinStrokeRadius, shape->strokeWidth * kScale * 0.5f);
                FlatPoly p{{}, false, path->closed != 0,
                           toColor565(shape->stroke.color, shape->opacity), r, pts};
                snprintf(p.id, sizeof(p.id), "%s", shape->id);
                out.push_back(std::move(p));
            }
        }
    }
}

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
    return nsvgParse(doc.data(), "px", 96.0f);
}

// High-quality scanline fill used once at boot when baking static caches.
void bakeFillScanline(lgfx::LGFX_Sprite& target, const int32_t* xy, size_t count,
                      int32_t offX, int32_t offY, uint16_t color,
                      std::vector<int32_t>& crossings,
                      uint8_t* maskBuf, int32_t maskW, int32_t maskH)
{
    int32_t minY = xy[1] - offY, maxY = minY;
    for (size_t i = 1; i < count; ++i)
    {
        const int32_t vy = xy[i * 2 + 1] - offY;
        if (vy < minY) minY = vy;
        if (vy > maxY) maxY = vy;
    }
    minY = std::max<int32_t>(minY, 0);
    maxY = std::min<int32_t>(maxY, target.height() - 1);

    for (int32_t y = minY; y <= maxY; ++y)
    {
        crossings.clear();
        for (size_t i = 0, j = count - 1; i < count; j = i++)
        {
            const int32_t y0 = xy[j * 2 + 1] - offY;
            const int32_t y1 = xy[i * 2 + 1] - offY;
            if ((y0 <= y) != (y1 <= y))
            {
                const int32_t x0 = xy[j * 2] - offX;
                const int32_t x1 = xy[i * 2] - offX;
                crossings.push_back(x0 + (int32_t)(((int64_t)(y - y0) * (x1 - x0)) / (y1 - y0)));
            }
        }
        std::sort(crossings.begin(), crossings.end());
        for (size_t k = 0; k + 1 < crossings.size(); k += 2)
        {
            const int32_t x0 = std::max<int32_t>(crossings[k], 0);
            const int32_t x1 = std::min<int32_t>(crossings[k + 1], target.width() - 1);
            if (x1 >= x0)
            {
                target.drawFastHLine(x0, y, x1 - x0 + 1, color);
                if (maskBuf && y >= 0 && y < maskH)
                    memset(maskBuf + y * maskW + x0, 1, (size_t)(x1 - x0 + 1));
            }
        }
    }
}

void bakePoly(lgfx::LGFX_Sprite& target, const int32_t* xy, size_t count,
              bool fill, bool closed, uint16_t color, float radius,
              int32_t offX, int32_t offY, std::vector<int32_t>& crossings,
              uint8_t* maskBuf = nullptr, int32_t maskW = 0, int32_t maskH = 0)
{
    if (count < 2)
        return;
    if (fill)
    {
        bakeFillScanline(target, xy, count, offX, offY, color,
                         crossings, maskBuf, maskW, maskH);
        return;
    }
    const int32_t* pts = xy;
    for (size_t i = 0; i + 1 < count; ++i, pts += 2)
        target.drawWideLine(pts[0] - offX, pts[1] - offY,
                            pts[2] - offX, pts[3] - offY, radius, color);
    if (closed && count > 2)
        target.drawWideLine(pts[0] - offX, pts[1] - offY,
                            xy[0] - offX, xy[1] - offY, radius, color);
}

static bool rectsOverlap(const VitruveFigure::DirtyRect& a, const VitruveFigure::DirtyRect& b)
{
    if (a.empty() || b.empty())
        return false;
    return a.x < (b.x + b.w) && (a.x + a.w) > b.x &&
           a.y < (b.y + b.h) && (a.y + a.h) > b.y;
}

static VitruveFigure::DirtyRect unionRect(const VitruveFigure::DirtyRect& a,
                                          const VitruveFigure::DirtyRect& b)
{
    if (a.empty()) return b;
    if (b.empty()) return a;
    const int16_t x0 = std::min(a.x, b.x);
    const int16_t y0 = std::min(a.y, b.y);
    const int16_t x1 = std::max<int16_t>(a.x + a.w, b.x + b.w);
    const int16_t y1 = std::max<int16_t>(a.y + a.h, b.y + b.h);
    return {x0, y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0)};
}
} // namespace

bool VitruveFigure::begin()
{
    static const char* const kLimbIds[LIMB_COUNT] = {
        "right-arm", "left-arm", "right-leg", "left-leg",
    };

    for (int i = 0; i < LIMB_COUNT; ++i)
        findPivot(vitruve_svg, kLimbIds[i], limbs_[i].pivotX, limbs_[i].pivotY);

    std::string doc(vitruve_svg);
    NSVGimage* img = parseDoc(doc);
    if (!img)
        return false;
    std::vector<FlatPoly> polys;
    collectShapes(img, polys);
    nsvgDelete(img);
    doc.clear();
    doc.shrink_to_fit();

    bgPolys_.clear();
    fgPolys_.clear();
    bool seenLimb = false;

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
            seenLimb = true;
            limbs_[limb].polys.push_back(
                LimbPoly{p.fill, p.closed, p.color, p.radius, std::move(p.xy)});
        }
        else
        {
            StaticPoly sp{p.fill, p.closed, p.color, p.radius, {}};
            sp.xy.reserve(p.xy.size());
            for (float v : p.xy)
                sp.xy.push_back((int32_t)lroundf(v * kScale));
            if (!seenLimb)
                bgPolys_.push_back(std::move(sp));
            else
                fgPolys_.push_back(std::move(sp));
        }
    }
    polys.clear();
    polys.shrink_to_fit();

    for (int i = 0; i < LIMB_COUNT; ++i)
    {
        if (limbs_[i].polys.empty())
            Serial.printf("vitruve: no geometry found for limb '%s'\n", kLimbIds[i]);
    }

    // 1. Allocate static backdrop sprite (paper + Vitruvian circle) in PSRAM.
    bgSprite_.setColorDepth(16);
    bgSprite_.setPsram(true);
    if (bgSprite_.createSprite(kScreenSize, kScreenSize) == nullptr)
    {
        Serial.println("vitruve: failed to allocate backdrop sprite");
        return false;
    }

    // 2. Allocate static foreground sprite (torso + head) into a tight
    // internal-SRAM crop.
    if (!fgPolys_.empty())
    {
        int32_t minX = kScreenSize, minY = kScreenSize, maxX = 0, maxY = 0;
        for (const StaticPoly& p : fgPolys_)
        {
            for (size_t i = 0; i + 1 < p.xy.size(); i += 2)
            {
                minX = std::min(minX, p.xy[i]);
                maxX = std::max(maxX, p.xy[i]);
                minY = std::min(minY, p.xy[i + 1]);
                maxY = std::max(maxY, p.xy[i + 1]);
            }
        }
        constexpr int32_t kPad = 3;
        minX = std::max<int32_t>(0, minX - kPad);
        minY = std::max<int32_t>(0, minY - kPad);
        maxX = std::min<int32_t>(kScreenSize - 1, maxX + kPad);
        maxY = std::min<int32_t>(kScreenSize - 1, maxY + kPad);

        fgX_ = (int16_t)minX;
        fgY_ = (int16_t)minY;
        fgW_ = (int16_t)(maxX - minX + 1);
        fgH_ = (int16_t)(maxY - minY + 1);

        fgSprite_.setColorDepth(16);
        fgSprite_.setPsram(false); // keep ~40 KB overlay in fast internal SRAM
        if (fgSprite_.createSprite(fgW_, fgH_) == nullptr)
        {
            // Fallback to PSRAM if internal SRAM is fragmented
            fgSprite_.setPsram(true);
            if (fgSprite_.createSprite(fgW_, fgH_) == nullptr)
            {
                Serial.println("vitruve: failed to allocate foreground sprite");
                return false;
            }
        }
    }

    bakeStaticLayers();
    initialized_ = false;
    dirty_ = true;
    return true;
}

void VitruveFigure::bakeStaticLayers()
{
    // Bake static backdrop (paper + Vitruvian circle).
    bgSprite_.fillSprite(bgColor565_);
    for (const StaticPoly& p : bgPolys_)
    {
        const uint16_t col = p.fill ? bgColor565_ : p.color;
        bakePoly(bgSprite_, p.xy.data(), p.xy.size() / 2,
                 p.fill, p.closed, col, p.radius, 0, 0, crossings_);
    }

    // Bake static foreground (torso + head) with paper-blended AA edges and
    // chroma-key transparency outside the torso/head fill mask.
    if (fgW_ > 0 && fgH_ > 0 && !fgPolys_.empty())
    {
        fgSprite_.fillSprite(bgColor565_);
        std::vector<uint8_t> fillMask((size_t)fgW_ * (size_t)fgH_, 0);
        for (const StaticPoly& p : fgPolys_)
        {
            const uint16_t col = p.fill ? bgColor565_ : p.color;
            bakePoly(fgSprite_, p.xy.data(), p.xy.size() / 2,
                     p.fill, p.closed, col, p.radius,
                     fgX_, fgY_, crossings_, fillMask.data(), fgW_, fgH_);
        }

        const uint16_t bgRaw = swap16(bgColor565_);
        uint16_t* fgBuf = (uint16_t*)fgSprite_.getBuffer();
        fgSpans_.resize((size_t)fgH_);
        for (int32_t row = 0; row < fgH_; ++row)
        {
            uint16_t* rbuf = fgBuf + row * fgW_;
            const uint8_t* rmask = fillMask.data() + row * fgW_;
            int16_t x0 = fgW_, x1 = -1;
            for (int32_t col = 0; col < fgW_; ++col)
            {
                if (rbuf[col] == bgRaw && rmask[col] == 0)
                {
                    rbuf[col] = kTranspKeyRaw;
                }
                else
                {
                    if (col < x0) x0 = (int16_t)col;
                    if (col > x1) x1 = (int16_t)col;
                }
            }
            fgSpans_[row] = {x0, x1};
        }
    }
}

void VitruveFigure::setBackgroundColor(uint16_t color565)
{
    if (bgColor565_ == color565)
        return;
    bgColor565_ = color565;
    bakeStaticLayers();
    initialized_ = false;
    dirty_ = true;
}

void VitruveFigure::setLimbAngle(LimbId limb, float degrees)
{
    if (limbs_[limb].angle != degrees)
    {
        limbs_[limb].angle = degrees;
        dirty_ = true;
    }
}

void VitruveFigure::restoreRect(uint16_t* dst, const uint16_t* src, const DirtyRect& r)
{
    if (r.empty())
        return;
    const size_t rowBytes = (size_t)r.w * sizeof(uint16_t);
    for (int32_t y = r.y; y < r.y + r.h; ++y)
    {
        const size_t off = (size_t)y * kScreenSize + (size_t)r.x;
        memcpy(dst + off, src + off, rowBytes);
    }
}

void VitruveFigure::blitForeground(uint16_t* dst)
{
    if (fgW_ <= 0 || fgH_ <= 0)
        return;
    const uint16_t* src = (const uint16_t*)fgSprite_.getBuffer();
    for (int32_t row = 0; row < fgH_; ++row)
    {
        const RowSpan span = fgSpans_[row];
        if (span.x1 < span.x0)
            continue;
        const uint16_t* s = src + row * fgW_;
        uint16_t* d = dst + (fgY_ + row) * kScreenSize + fgX_;
        for (int32_t col = span.x0; col <= span.x1; ++col)
        {
            const uint16_t px = s[col];
            if (px != kTranspKeyRaw)
                d[col] = px;
        }
    }
}

void VitruveFigure::render(lgfx::LGFX_Sprite& target, std::vector<DirtyRect>& outDirty)
{
    outDirty.clear();
    if (initialized_ && !dirty_)
        return;

    uint16_t* dst = (uint16_t*)target.getBuffer();
    const uint16_t* bg = (const uint16_t*)bgSprite_.getBuffer();
    const int32_t bufW = target.width();
    const int32_t bufH = target.height();

    bool redrawLimb[LIMB_COUNT] = {false, false, false, false};

    if (!initialized_)
    {
        memcpy(dst, bg, (size_t)bufW * (size_t)bufH * sizeof(uint16_t));
        for (int i = 0; i < LIMB_COUNT; ++i)
            redrawLimb[i] = true;
    }
    else
    {
        // 1. Identify limbs whose angle changed and restore their previous
        //    bounding boxes from the clean static backdrop.
        for (int i = 0; i < LIMB_COUNT; ++i)
        {
            if (limbs_[i].angle != limbs_[i].renderedAngle)
            {
                redrawLimb[i] = true;
                restoreRect(dst, bg, limbs_[i].prevBounds);
            }
        }
        // 2. If a restored rect overlapped a stationary limb, redraw that limb too.
        for (int i = 0; i < LIMB_COUNT; ++i)
        {
            if (!redrawLimb[i])
                continue;
            for (int j = 0; j < LIMB_COUNT; ++j)
            {
                if (!redrawLimb[j] && rectsOverlap(limbs_[i].prevBounds, limbs_[j].prevBounds))
                    redrawLimb[j] = true;
            }
        }
    }

    // 3. Rotate and rasterize active limbs directly into the RGB565 buffer.
    for (int idx = 0; idx < LIMB_COUNT; ++idx)
    {
        Limb& limb = limbs_[idx];
        if (!redrawLimb[idx] || limb.polys.empty())
            continue;

        const float rad = limb.angle * (float)M_PI / 180.0f;
        const float cs = cosf(rad) * kScale;
        const float sn = sinf(rad) * kScale;
        const float pvx = limb.pivotX;
        const float pvy = limb.pivotY;
        const float ox = pvx * kScale + 0.5f;
        const float oy = pvy * kScale + 0.5f;

        int32_t minX = bufW, minY = bufH, maxX = -1, maxY = -1;

        for (const LimbPoly& p : limb.polys)
        {
            const size_t n = p.xy.size() / 2;
            scratch_.resize(n * 2);
            const float* srcXY = p.xy.data();
            int32_t* dstXY = scratch_.data();
            for (size_t i = 0; i < n; ++i)
            {
                const float dx = srcXY[i * 2] - pvx;
                const float dy = srcXY[i * 2 + 1] - pvy;
                const int32_t sx = (int32_t)(dx * cs - dy * sn + ox);
                const int32_t sy = (int32_t)(dx * sn + dy * cs + oy);
                dstXY[i * 2] = sx;
                dstXY[i * 2 + 1] = sy;
                if (sx < minX) minX = sx;
                if (sx > maxX) maxX = sx;
                if (sy < minY) minY = sy;
                if (sy > maxY) maxY = sy;
            }
            const uint16_t polyColor = p.fill ? bgColor565_ : p.color;
            drawPolyFast(dst, bufW, bufH, dstXY, n, p.fill, p.closed, polyColor);
        }

        DirtyRect currBounds{};
        if (maxX >= minX && maxY >= minY)
        {
            constexpr int32_t kPad = 2;
            const int32_t x0 = std::max<int32_t>(0, minX - kPad);
            const int32_t y0 = std::max<int32_t>(0, minY - kPad);
            const int32_t x1 = std::min<int32_t>(bufW - 1, maxX + kPad);
            const int32_t y1 = std::min<int32_t>(bufH - 1, maxY + kPad);
            currBounds = {(int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0 + 1), (int16_t)(y1 - y0 + 1)};
        }

        if (initialized_)
        {
            const DirtyRect u = unionRect(limb.prevBounds, currBounds);
            if (!u.empty())
                outDirty.push_back(u);
        }

        limb.prevBounds = currBounds;
        limb.renderedAngle = limb.angle;
    }

    // 4. Composite cached torso + head overlay on top of limb joints.
    blitForeground(dst);

    if (!initialized_)
    {
        outDirty.push_back({0, 0, (int16_t)bufW, (int16_t)bufH});
        initialized_ = true;
    }

    dirty_ = false;
}

void VitruveFigure::drawPolyFast(uint16_t* buf, int32_t bufW, int32_t bufH,
                                 const int32_t* xy, size_t count,
                                 bool fill, bool closed, uint16_t color565)
{
    if (count < 2)
        return;
    if (fill)
    {
        fillScanlineFast(buf, bufW, bufH, xy, count, color565);
        return;
    }
    const int32_t* p = xy;
    for (size_t i = 0; i + 1 < count; ++i, p += 2)
        drawWuLine565(buf, bufW, bufH, p[0], p[1], p[2], p[3], color565);
    if (closed && count > 2)
        drawWuLine565(buf, bufW, bufH, p[0], p[1], xy[0], xy[1], color565);
}

void VitruveFigure::fillScanlineFast(uint16_t* buf, int32_t bufW, int32_t bufH,
                                     const int32_t* xy, size_t count, uint16_t color565)
{
    struct Edge
    {
        int32_t yMin;
        int32_t yMax;
        int32_t xFp16;
        int32_t dxFp16;
    };

    // Build compact non-horizontal edge list once (1 division per edge, not per scanline).
    static std::vector<Edge> edges;
    edges.clear();
    int32_t minY = bufH, maxY = -1;

    for (size_t i = 0, j = count - 1; i < count; j = i++)
    {
        int32_t x0 = xy[j * 2], y0 = xy[j * 2 + 1];
        int32_t x1 = xy[i * 2], y1 = xy[i * 2 + 1];
        if (y0 == y1)
            continue;
        if (y0 > y1)
        {
            std::swap(x0, x1);
            std::swap(y0, y1);
        }
        if (y1 <= 0 || y0 >= bufH)
            continue;
        const int32_t dxFp16 = ((x1 - x0) << 16) / (y1 - y0);
        int32_t xStart = x0 << 16;
        int32_t yStart = y0;
        if (yStart < 0)
        {
            xStart += dxFp16 * (-yStart);
            yStart = 0;
        }
        const int32_t yEnd = std::min(y1, bufH);
        if (yStart < minY) minY = yStart;
        if (yEnd - 1 > maxY) maxY = yEnd - 1;
        edges.push_back({yStart, yEnd, xStart, dxFp16});
    }

    if (edges.empty() || minY > maxY)
        return;

    const uint16_t rawColor = swap16(color565);

    for (int32_t y = minY; y <= maxY; ++y)
    {
        crossings_.clear();
        for (const Edge& e : edges)
        {
            if (y >= e.yMin && y < e.yMax)
                crossings_.push_back((e.xFp16 + e.dxFp16 * (y - e.yMin)) >> 16);
        }
        std::sort(crossings_.begin(), crossings_.end());
        uint16_t* row = buf + y * bufW;
        for (size_t k = 0; k + 1 < crossings_.size(); k += 2)
        {
            const int32_t x0 = std::max<int32_t>(crossings_[k], 0);
            const int32_t x1 = std::min<int32_t>(crossings_[k + 1], bufW - 1);
            if (x1 < x0)
                continue;
            const int32_t w = x1 - x0 + 1;
            if (rawColor == 0xFFFFu)
            {
                memset(row + x0, 0xFF, (size_t)w * sizeof(uint16_t));
            }
            else
            {
                uint16_t* dst = row + x0;
                for (int32_t i = 0; i < w; ++i)
                    dst[i] = rawColor;
            }
        }
    }
}

// Fast fixed-point (16.16) Xiaolin Wu anti-aliased line renderer directly on
// LovyanGFX's byte-swapped RGB565 buffer.
void VitruveFigure::drawWuLine565(uint16_t* buf, int32_t bufW, int32_t bufH,
                                  int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                                  uint16_t color565)
{
    const uint16_t rawColor = swap16(color565);
    const uint32_t fgRB = color565 & 0xF81Fu;
    const uint32_t fgG  = color565 & 0x07E0u;

    auto plot = [&](int32_t x, int32_t y, uint32_t a) {
        if ((uint32_t)x >= (uint32_t)bufW || (uint32_t)y >= (uint32_t)bufH || a == 0)
            return;
        uint16_t& px = buf[y * bufW + x];
        if (a >= 31)
            px = rawColor;
        else
            px = blend565Swapped(px, fgRB, fgG, a);
    };

    int32_t dx = x1 - x0;
    int32_t dy = y1 - y0;

    if (dx == 0 && dy == 0)
    {
        plot(x0, y0, 32);
        return;
    }

    if (abs(dx) >= abs(dy))
    {
        if (x0 > x1)
        {
            std::swap(x0, x1);
            std::swap(y0, y1);
            dx = -dx;
            dy = -dy;
        }
        const int32_t grad = (dy << 16) / dx;
        int32_t yf = y0 << 16;
        for (int32_t x = x0; x <= x1; ++x)
        {
            const int32_t yi = yf >> 16;
            const uint32_t frac = (uint32_t)((yf >> 11) & 31); // 0..31
            plot(x, yi, 32u - frac);
            plot(x, yi + 1, frac);
            yf += grad;
        }
    }
    else
    {
        if (y0 > y1)
        {
            std::swap(x0, x1);
            std::swap(y0, y1);
            dx = -dx;
            dy = -dy;
        }
        const int32_t grad = (dx << 16) / dy;
        int32_t xf = x0 << 16;
        for (int32_t y = y0; y <= y1; ++y)
        {
            const int32_t xi = xf >> 16;
            const uint32_t frac = (uint32_t)((xf >> 11) & 31); // 0..31
            plot(xi, y, 32u - frac);
            plot(xi + 1, y, frac);
            xf += grad;
        }
    }
}
