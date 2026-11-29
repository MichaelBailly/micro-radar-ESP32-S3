#pragma once

#include <cmath>
#include <utility>

#include "Aircraft.h"

struct TrackedAircraft {
    Aircraft state;
    unsigned long lastSeen;

    // blending state
    float blendFromLat = 0.0f;
    float blendFromLon = 0.0f;
    float blendAlpha = 1.0f;  // 1.0 = blend complete, no interpolation active

    unsigned long lastTick = 0;

    // precomputed trig for current state (recomputed only on arrival/update)
    float headingSin = 0.0f;
    float headingCos = 1.0f;
    float cosLat = 1.0f;

    // first appearance, no blend needed
    TrackedAircraft(const Aircraft& ac, unsigned long now)
        : state(ac), lastSeen(now),
          blendFromLat(ac.latitude),
          blendFromLon(ac.longitude),
          blendAlpha(1.0f),
          lastTick(now)
    {
        CacheTrig();
    }

    // subsequent update — blend from current visual position
    void Update(const Aircraft& newState, unsigned long now) {
        // capture visual position at moment of update before switching state
        auto [curLat, curLon] = GetDisplayPosition(now);
        blendFromLat = curLat;
        blendFromLon = curLon;
        blendAlpha = 0.0f;  // restart blend

        state = newState;
        lastSeen = now;
        lastTick = now;
        CacheTrig();
    }

    void Tick(unsigned long now) {
        const float deltaSeconds = (now - lastTick) / 1000.0f;
        lastTick = now;

        constexpr float blendSpeed = 0.15f; // lower = slower, higher = faster
        blendAlpha = min(blendAlpha + deltaSeconds * blendSpeed, 1.0f);
    }

    std::pair<float, float> GetDisplayPosition(unsigned long now) const {
        auto [deadLat, deadLon] = PredictPosition(now);

        if (blendAlpha >= 1.0f)
            return { deadLat, deadLon };

        // ease-in-out for smoother feel
        const float t = blendAlpha * blendAlpha * (3.0f - 2.0f * blendAlpha);

        return {
            blendFromLat + t * (deadLat - blendFromLat),
            blendFromLon + t * (deadLon - blendFromLon)
        };
    }

    std::pair<float, float> PredictPosition(unsigned long now) const {
        float dataAgeOnArrival = 0.0f;
        if (state.timePosition > 0 && state.lastContact > 0)
            dataAgeOnArrival = static_cast<float>(state.lastContact - state.timePosition);

        const float localElapsed = (now - lastSeen) / 1000.0f;
        const float dt = localElapsed + dataAgeOnArrival;

        constexpr float latMetersPerDeg = 111320.0f;
        const float dist = state.velocity * dt;
        const float deltaLat = (dist * headingCos) / latMetersPerDeg;
        const float deltaLon = (dist * headingSin) / (latMetersPerDeg * cosLat);

        return { state.latitude + deltaLat, state.longitude + deltaLon };
    }

private:
    void CacheTrig() {
        const float headingRad = radians(state.trueTrack);
        headingSin = std::sin(headingRad);
        headingCos = std::cos(headingRad);
        cosLat = std::max(0.05f, static_cast<float>(std::cos(radians(state.latitude))));
    }
};