#pragma once
#include <Arduino.h>
#include "radar_ld6002b.h"

static constexpr int HAR_WINDOW = 40;
static constexpr int HAR_FEATURES = 6;
static constexpr int HAR_TRACKS = 1;

struct FeatureTrack {
    float values[HAR_WINDOW][HAR_FEATURES] = {};
    float previousX = 0, previousY = 0, previousZ = 0;
    uint32_t previousMillis = 0;
    bool hasPrevious = false;
    uint16_t samples = 0;
    uint8_t writeIndex = 0;
};

void featuresReset(FeatureTrack &track);
void featuresPush(FeatureTrack &track, const RadarTarget &target);
bool featuresWindowReady(const FeatureTrack &track);
void featuresCopyWindow(const FeatureTrack &track,
                        float out[HAR_WINDOW][HAR_FEATURES]);
