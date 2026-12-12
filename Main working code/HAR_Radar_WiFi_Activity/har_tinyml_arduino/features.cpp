#include "features.h"
#include <math.h>
#include <string.h>

void featuresReset(FeatureTrack &t) {
    memset(&t, 0, sizeof(t));
}

void featuresPush(FeatureTrack &t, const RadarTarget &g) {
    const uint32_t now = millis();
    float speed = 0.0f;
    float dz = 0.0f;

    if (t.hasPrevious) {
        const float dx = g.x - t.previousX;
        const float dy = g.y - t.previousY;
        dz = g.z - t.previousZ;
        float dt = (now - t.previousMillis) / 1000.0f;
        if (dt < 0.001f) dt = 0.001f;
        speed = sqrtf(dx * dx + dy * dy + dz * dz) / dt;
    }

    t.previousX = g.x;
    t.previousY = g.y;
    t.previousZ = g.z;
    t.previousMillis = now;
    t.hasPrevious = true;

    float *row = t.values[t.writeIndex];
    row[0] = g.x;
    row[1] = g.y;
    row[2] = g.z;
    row[3] = float(g.doppler);
    row[4] = speed;
    row[5] = dz;

    t.writeIndex = (t.writeIndex + 1) % HAR_WINDOW;
    if (t.samples < HAR_WINDOW) ++t.samples;
}

bool featuresWindowReady(const FeatureTrack &t) {
    return t.samples >= HAR_WINDOW;
}

void featuresCopyWindow(const FeatureTrack &t,
                        float out[HAR_WINDOW][HAR_FEATURES]) {
    for (int i = 0; i < HAR_WINDOW; ++i) {
        const int src = (t.writeIndex + i) % HAR_WINDOW;
        for (int f = 0; f < HAR_FEATURES; ++f)
            out[i][f] = t.values[src][f];
    }
}
