#pragma once
#include <Arduino.h>

static constexpr uint8_t RADAR_MAX_TARGETS = 3;

struct RadarTarget {
    float x = 0, y = 0, z = 0;
    int32_t doppler = 0;
    int32_t cluster_id = -1;
    float distance = 0, angle_deg = 0;
};

struct RadarFrame {
    uint16_t type = 0;
    uint16_t payload_length = 0;
    uint8_t target_count = 0;
    RadarTarget targets[RADAR_MAX_TARGETS];
    char firmware[80] = {0};
};

void radarBegin();
bool radarReadFrame(RadarFrame &out);
uint32_t radarValidFrames();
uint32_t radarInvalidFrames();
uint32_t radarTargetFrames();
