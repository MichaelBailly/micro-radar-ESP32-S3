#include <unity.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

#include "RadarRenderer.h"

// Track heap allocations inside hot render sections to enforce zero-alloc frames
static std::atomic<bool> gTrackAllocs{ false };
static std::atomic<size_t> gAllocCount{ 0 };

__attribute__((noinline)) void* operator new(std::size_t size)
{
    if (gTrackAllocs.load(std::memory_order_relaxed))
        gAllocCount.fetch_add(1, std::memory_order_relaxed);
    void* ptr = std::malloc(size);
    if (!ptr)
        throw std::bad_alloc();
    return ptr;
}

__attribute__((noinline)) void operator delete(void* ptr) noexcept
{
    std::free(ptr);
}

__attribute__((noinline)) void operator delete(void* ptr, std::size_t) noexcept
{
    std::free(ptr);
}

namespace
{
    // Software 480x480 16-bit RGB565 framebuffer canvas with full instrumentation
    class SoftwareRGB565Canvas
    {
    public:
        static constexpr int W = radar::SCREEN_SIZE;
        static constexpr int H = radar::SCREEN_SIZE;

        std::vector<uint16_t> backbuffer;
        std::vector<uint16_t> frontbuffer;

        int clearCalls = 0;
        int triangleCalls = 0;
        int lineCalls = 0;
        int circleCalls = 0;
        int fillCircleCalls = 0;
        int textColorCalls = 0;
        int textDrawCalls = 0;
        int presentCalls = 0;
        int outOfBoundsSweepVertices = 0;
        uint64_t pixelsWritten = 0;

        SoftwareRGB565Canvas()
            : backbuffer(W * H, 0), frontbuffer(W * H, 0)
        {
        }

        void ResetCounters()
        {
            clearCalls = 0;
            triangleCalls = 0;
            lineCalls = 0;
            circleCalls = 0;
            fillCircleCalls = 0;
            textColorCalls = 0;
            textDrawCalls = 0;
            presentCalls = 0;
            outOfBoundsSweepVertices = 0;
            pixelsWritten = 0;
        }

        void Clear(uint16_t colour)
        {
            ++clearCalls;
            if (colour == 0) {
                std::memset(backbuffer.data(), 0, backbuffer.size() * sizeof(uint16_t));
            } else {
                std::fill(backbuffer.begin(), backbuffer.end(), colour);
            }
            pixelsWritten += backbuffer.size();
        }

        void FillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t colour)
        {
            ++triangleCalls;

            // Check vertex bounds for sweep/radar geometry
            auto checkVertex = [&](int vx, int vy) {
                if (vx < 0 || vx >= W || vy < 0 || vy >= H)
                    ++outOfBoundsSweepVertices;
            };
            checkVertex(x0, y0);
            checkVertex(x1, y1);
            checkVertex(x2, y2);

            // Rasterize triangle into RGB565 backbuffer (bounding-box edge function)
            const int minX = std::max(0, std::min({ x0, x1, x2 }));
            const int maxX = std::min(W - 1, std::max({ x0, x1, x2 }));
            const int minY = std::max(0, std::min({ y0, y1, y2 }));
            const int maxY = std::min(H - 1, std::max({ y0, y1, y2 }));

            auto edge = [](int ax, int ay, int bx, int by, int cx, int cy) {
                return (cx - ax) * (by - ay) - (cy - ay) * (bx - ax);
            };

            const int area = edge(x0, y0, x1, y1, x2, y2);
            if (area == 0)
                return;

            for (int y = minY; y <= maxY; ++y) {
                uint16_t* row = backbuffer.data() + y * W;
                for (int x = minX; x <= maxX; ++x) {
                    const int w0 = edge(x1, y1, x2, y2, x, y);
                    const int w1 = edge(x2, y2, x0, y0, x, y);
                    const int w2 = edge(x0, y0, x1, y1, x, y);
                    if ((area > 0 && w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                        (area < 0 && w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                        row[x] = colour;
                        ++pixelsWritten;
                    }
                }
            }
        }

        void DrawLine(int x0, int y0, int x1, int y1, uint16_t colour)
        {
            ++lineCalls;
            int dx = std::abs(x1 - x0);
            int dy = -std::abs(y1 - y0);
            int sx = x0 < x1 ? 1 : -1;
            int sy = y0 < y1 ? 1 : -1;
            int err = dx + dy;

            for (;;) {
                if (x0 >= 0 && x0 < W && y0 >= 0 && y0 < H) {
                    backbuffer[y0 * W + x0] = colour;
                    ++pixelsWritten;
                }
                if (x0 == x1 && y0 == y1)
                    break;
                const int e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
            }
        }

        void DrawCircle(int cx, int cy, int r, uint16_t colour)
        {
            ++circleCalls;
            int x = r;
            int y = 0;
            int err = 1 - x;
            auto plot = [&](int px, int py) {
                if (px >= 0 && px < W && py >= 0 && py < H) {
                    backbuffer[py * W + px] = colour;
                    ++pixelsWritten;
                }
            };
            while (x >= y) {
                plot(cx + x, cy + y); plot(cx + y, cy + x);
                plot(cx - y, cy + x); plot(cx - x, cy + y);
                plot(cx - x, cy - y); plot(cx - y, cy - x);
                plot(cx + y, cy - x); plot(cx + x, cy - y);
                ++y;
                if (err < 0) err += 2 * y + 1;
                else { --x; err += 2 * (y - x + 1); }
            }
        }

        void FillCircle(int cx, int cy, int r, uint16_t colour)
        {
            ++fillCircleCalls;
            const int r2 = r * r;
            const int minY = std::max(0, cy - r);
            const int maxY = std::min(H - 1, cy + r);
            const int minX = std::max(0, cx - r);
            const int maxX = std::min(W - 1, cx + r);
            for (int y = minY; y <= maxY; ++y) {
                const int dy = y - cy;
                for (int x = minX; x <= maxX; ++x) {
                    const int dx = x - cx;
                    if (dx * dx + dy * dy <= r2) {
                        backbuffer[y * W + x] = colour;
                        ++pixelsWritten;
                    }
                }
            }
        }

        void SetTextColor(uint16_t) { ++textColorCalls; }
        void SetTextAlign(radar::TextAlign) {}

        void DrawText(const char* text, int, int)
        {
            ++textDrawCalls;
            // Approximate glyph pixel writes (size 2 = ~12x16 per char, ~30% lit)
            pixelsWritten += std::strlen(text) * 58;
        }

        void Present()
        {
            ++presentCalls;
            std::memcpy(frontbuffer.data(), backbuffer.data(), backbuffer.size() * sizeof(uint16_t));
        }
    };

    std::vector<radar::AircraftSnapshot> MakeSyntheticAircraft(size_t count, const radar::RadarViewConfig& cfg)
    {
        std::vector<radar::AircraftSnapshot> list;
        list.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            const float angle = static_cast<float>(i) * 2.39996f; // golden angle spread
            const float frac = 0.1f + 0.75f * (static_cast<float>(i % 10) / 10.0f);
            const float heading = static_cast<float>((i * 37) % 360) * radar::DEG_TO_RAD_F;

            radar::AircraftSnapshot ac{};
            ac.lat = static_cast<float>(cfg.latitude + std::sin(angle) * cfg.radius * frac);
            ac.lon = static_cast<float>(cfg.longitude + std::cos(angle) * cfg.radius * frac);
            ac.velocity = 180.0f + static_cast<float>((i * 13) % 120);
            ac.baroAltitude = 3000.0f + static_cast<float>((i * 500) % 9000);
            ac.headingSin = std::sin(heading);
            ac.headingCos = std::cos(heading);
            std::snprintf(ac.callsign, sizeof(ac.callsign), "AFR%03zu", i);
            list.push_back(ac);
        }
        return list;
    }

    double BenchmarkFrames(
        SoftwareRGB565Canvas& canvas,
        const radar::RadarViewConfig& cfg,
        const std::vector<radar::AircraftSnapshot>& aircraft,
        int frames,
        const char* label)
    {
        using Clock = std::chrono::steady_clock;

        canvas.ResetCounters();
        const auto start = Clock::now();
        for (int f = 0; f < frames; ++f) {
            radar::RenderRadarFrame(canvas, cfg, aircraft, true, static_cast<unsigned long>(f * 33), 19);
        }
        const auto end = Clock::now();

        const double totalMs = std::chrono::duration<double, std::milli>(end - start).count();
        const double avgMs = totalMs / frames;
        const double fps = 1000.0 / avgMs;
        const double pxPerFrame = static_cast<double>(canvas.pixelsWritten) / frames;

        std::printf(
            "[PERF] %-26s | %3d frames | avg %.3f ms/frame (%.1f FPS) | %.0f px/frame\n",
            label, frames, avgMs, fps, pxPerFrame
        );
        return avgMs;
    }
}

void test_render_frame_draw_call_invariants_and_culling()
{
    SoftwareRGB565Canvas canvas;
    radar::RadarViewConfig cfg;
    cfg.latitude = 48.8566;
    cfg.longitude = 2.3522;
    cfg.radius = 0.5;
    cfg.showScanline = true;
    cfg.showInfoText = true;
    cfg.showTriangles = true;

    auto aircraft = MakeSyntheticAircraft(10, cfg);

    // Add 5 out-of-radar aircraft that must be culled
    for (int i = 0; i < 5; ++i) {
        radar::AircraftSnapshot farAc{};
        farAc.lat = static_cast<float>(cfg.latitude + cfg.radius * 2.0);
        farAc.lon = static_cast<float>(cfg.longitude + cfg.radius * 2.0);
        farAc.headingSin = 0.0f;
        farAc.headingCos = 1.0f;
        std::snprintf(farAc.callsign, sizeof(farAc.callsign), "FAR%d", i);
        aircraft.push_back(farAc);
    }

    radar::RenderRadarFrame(canvas, cfg, aircraft, true, 12345, 19);

    TEST_ASSERT_EQUAL_INT(1, canvas.clearCalls);
    TEST_ASSERT_EQUAL_INT(1, canvas.presentCalls);
    TEST_ASSERT_EQUAL_INT(3, canvas.circleCalls);
    // 24 sweep wedges + 10 visible aircraft triangles (5 far aircraft culled)
    TEST_ASSERT_EQUAL_INT(radar::SWEEP_SEGMENTS + 10, canvas.triangleCalls);
    // 1 leading sweep edge line
    TEST_ASSERT_EQUAL_INT(1, canvas.lineCalls);
    // Text color set ONCE per frame, not once per aircraft
    TEST_ASSERT_EQUAL_INT(1, canvas.textColorCalls);
    // 3 lines of info text per visible aircraft
    TEST_ASSERT_EQUAL_INT(30, canvas.textDrawCalls);
    // All sweep/triangle vertices stay inside the 480x480 framebuffer
    TEST_ASSERT_EQUAL_INT(0, canvas.outOfBoundsSweepVertices);
}

void test_render_frame_zero_heap_allocations()
{
    SoftwareRGB565Canvas canvas;
    radar::RadarViewConfig cfg;
    cfg.latitude = 48.8566;
    cfg.longitude = 2.3522;
    cfg.radius = 0.5;

    const auto aircraft = MakeSyntheticAircraft(30, cfg);

    // Warm up once
    radar::RenderRadarFrame(canvas, cfg, aircraft, true, 1000, 19);

    gAllocCount.store(0, std::memory_order_relaxed);
    gTrackAllocs.store(true, std::memory_order_relaxed);

    for (int i = 0; i < 10; ++i) {
        radar::RenderRadarFrame(canvas, cfg, aircraft, true, static_cast<unsigned long>(2000 + i * 33), 19);
    }

    gTrackAllocs.store(false, std::memory_order_relaxed);

    TEST_ASSERT_EQUAL_UINT32(0, static_cast<uint32_t>(gAllocCount.load()));
}

void test_sweep_stays_inside_outer_radius_full_rotation()
{
    SoftwareRGB565Canvas canvas;
    radar::RadarViewConfig cfg;
    cfg.showScanline = true;
    std::vector<radar::AircraftSnapshot> none;

    // Step across a full 360-degree sweep rotation (~18.85s)
    for (unsigned long t = 0; t < 20000; t += 250) {
        radar::RenderRadarFrame(canvas, cfg, none, true, t, 19);
    }

    TEST_ASSERT_EQUAL_INT(0, canvas.outOfBoundsSweepVertices);
}

void test_display_performance_benchmarks()
{
    SoftwareRGB565Canvas canvas;
    radar::RadarViewConfig cfg;
    cfg.latitude = 48.8566;
    cfg.longitude = 2.3522;
    cfg.radius = 0.5;
    cfg.showScanline = true;
    cfg.showInfoText = true;
    cfg.showTriangles = true;

    const auto empty = MakeSyntheticAircraft(0, cfg);
    const auto typical = MakeSyntheticAircraft(20, cfg);
    const auto heavy = MakeSyntheticAircraft(50, cfg);

    const double avgEmpty = BenchmarkFrames(canvas, cfg, empty, 100, "0 aircraft + sweep");
    const double avgTypical = BenchmarkFrames(canvas, cfg, typical, 100, "20 aircraft + sweep");
    const double avgHeavy = BenchmarkFrames(canvas, cfg, heavy, 100, "50 aircraft + sweep");

    cfg.showScanline = false;
    const double avgNoSweep = BenchmarkFrames(canvas, cfg, heavy, 100, "50 aircraft, no sweep");

    // Generous host-CPU budgets (software rasterizer + 460KB memcpy)
    TEST_ASSERT_TRUE(avgEmpty < 15.0);
    TEST_ASSERT_TRUE(avgTypical < 15.0);
    TEST_ASSERT_TRUE(avgHeavy < 15.0);
    TEST_ASSERT_TRUE(avgNoSweep < avgHeavy);
}

int main(int argc, char** argv)
{
    UNITY_BEGIN();
    RUN_TEST(test_render_frame_draw_call_invariants_and_culling);
    RUN_TEST(test_render_frame_zero_heap_allocations);
    RUN_TEST(test_sweep_stays_inside_outer_radius_full_rotation);
    RUN_TEST(test_display_performance_benchmarks);
    return UNITY_END();
}
