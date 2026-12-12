#include "radar_ld6002b.h"
#include <math.h>
#include <string.h>

namespace {
constexpr int RADAR_RX_PIN = 18;
constexpr int RADAR_TX_PIN = 17;
constexpr uint16_t MAX_PAYLOAD = 512;
HardwareSerial RadarUART(1);

uint8_t frameBuf[MAX_PAYLOAD + 9];
uint16_t used = 0;
uint16_t totalNeeded = 0;
uint32_t goodCount = 0, badCount = 0, targetCount = 0;

uint8_t complementXor(const uint8_t *p, size_t n) {
    uint8_t x = 0;
    for (size_t i = 0; i < n; ++i) x ^= p[i];
    return static_cast<uint8_t>(~x);
}
uint16_t u16le(const uint8_t *p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
int32_t i32le(const uint8_t *p) {
    uint32_t v = uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
                 (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
    return static_cast<int32_t>(v);
}
float f32le(const uint8_t *p) {
    float f;
    memcpy(&f, p, sizeof(f));
    return f;
}

bool decode(const uint8_t *b, uint16_t n, RadarFrame &out) {
    if (n < 8) return false;

    // TinyFrame header: SOF, ID[2], LEN[2], TYPE[2], HCHK.
    // Header LEN is little-endian in the received protocol frame.
    const uint16_t payloadLen = (uint16_t(b[3]) << 8) | uint16_t(b[4]);
    const uint16_t type = (uint16_t(b[5]) << 8) | b[6];
    const uint16_t expected = 8 + payloadLen + (payloadLen ? 1 : 0);

    if (payloadLen > MAX_PAYLOAD || n != expected) return false;
    if (b[7] != complementXor(b, 7)) return false;
    if (payloadLen && b[8 + payloadLen] != complementXor(b + 8, payloadLen))
        return false;

    out.type = type;
    out.payload_length = payloadLen;
    out.target_count = 0;
    memset(out.firmware, 0, sizeof(out.firmware));
    const uint8_t *p = b + 8;

    if (type == 0x0100) {
        size_t copyN = payloadLen;
        if (copyN >= sizeof(out.firmware)) copyN = sizeof(out.firmware) - 1;
        memcpy(out.firmware, p, copyN);
        return true;
    }

    if (type == 0x0A04) {
        if (payloadLen < 4) return false;
        const int32_t count = i32le(p);
        if (count < 0 || count > 100) return false;
        if (payloadLen != 4 + count * 20) return false;

        const uint8_t keep = count > RADAR_MAX_TARGETS
                           ? RADAR_MAX_TARGETS : uint8_t(count);
        for (uint8_t i = 0; i < keep; ++i) {
            const uint8_t *q = p + 4 + i * 20;
            RadarTarget &t = out.targets[i];
            t.x = f32le(q);
            t.y = f32le(q + 4);
            t.z = f32le(q + 8);
            t.doppler = i32le(q + 12);
            t.cluster_id = i32le(q + 16);
            t.distance = sqrtf(t.x * t.x + t.y * t.y);
            t.angle_deg = atan2f(t.x, t.y) * 180.0f / PI;
        }
        out.target_count = keep;
        ++targetCount;
    }
    // Other valid packet types are intentionally accepted and ignored.
    return true;
}
} // namespace

void radarBegin() {
    RadarUART.begin(115200, SERIAL_8N1, RADAR_RX_PIN, RADAR_TX_PIN);
    used = totalNeeded = 0;
}

bool radarReadFrame(RadarFrame &out) {
    while (RadarUART.available()) {
        const uint8_t ch = uint8_t(RadarUART.read());

        if (used == 0) {
            if (ch != 0x01) continue;
            frameBuf[used++] = ch;
            continue;
        }

        if (used >= sizeof(frameBuf)) {
            used = totalNeeded = 0;
            ++badCount;
            continue;
        }

        frameBuf[used++] = ch;

        if (used == 8) {
            if (frameBuf[7] != complementXor(frameBuf, 7)) {
                ++badCount;
                // The current byte may itself be a new SOF.
                used = 0;
                totalNeeded = 0;
                if (ch == 0x01) frameBuf[used++] = ch;
                continue;
            }

            const uint16_t payloadLen = (uint16_t(frameBuf[3]) << 8) | uint16_t(frameBuf[4]);
            if (payloadLen > MAX_PAYLOAD) {
                ++badCount;
                used = totalNeeded = 0;
                continue;
            }
            totalNeeded = 8 + payloadLen + (payloadLen ? 1 : 0);
        }

        if (totalNeeded && used == totalNeeded) {
            const bool ok = decode(frameBuf, used, out);
            used = totalNeeded = 0;
            if (ok) {
                ++goodCount;
                return true;
            }
            ++badCount;
        }
    }
    return false;
}

uint32_t radarValidFrames() { return goodCount; }
uint32_t radarInvalidFrames() { return badCount; }
uint32_t radarTargetFrames() { return targetCount; }
