#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include <U8g2lib.h>
#include <math.h>
#include "radar_ld6002b.h"
#include "features.h"
#include "activity_model.h"

// Existing confirmed hardware wiring: ESP32-S3 radar UART RX=18 TX=17;
// SH1106 OLED SDA=8 SCL=9. Do not change these pins.
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, 9, 8);

static const char *AP_SSID = "HAR-Radar";
static const char *AP_PASSWORD = "har12345";
static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_GATEWAY(192, 168, 4, 1);
static const IPAddress AP_SUBNET(255, 255, 255, 0);

WebServer server(80);
static RadarFrame frame;
static FeatureTrack activityTracks[RADAR_MAX_TARGETS];
static uint8_t visiblePeople = 0;
static uint32_t totalSamples = 0;

struct PersonState {
    bool active = false;
    int32_t clusterId = -1;
    float x = 0, y = 0, z = 0, distance = 0, angle = 0;
    float confidence = 0;
    char activity[16] = "ABSENT";
    uint32_t lastSeen = 0;
};
static PersonState persons[RADAR_MAX_TARGETS];
static bool targetUsed[RADAR_MAX_TARGETS] = {false, false, false};
static uint32_t lastDisplay = 0;
static uint32_t lastStatus = 0;


static const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>HAR Radar Monitor</title>
<style>
:root{color-scheme:dark}*{box-sizing:border-box}body{margin:0;background:#0b1220;color:#eaf1ff;font-family:Arial,sans-serif}
header{padding:22px 18px;background:#111d33;border-bottom:1px solid #263653}
h1{font-size:22px;margin:0 0 6px}small{color:#a9bad5}.wrap{max-width:760px;margin:auto;padding:16px}
.grid{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}
.card{background:#14213a;border:1px solid #2a3c5c;border-radius:15px;padding:16px;min-height:100px}
.wide{grid-column:1/-1}.label{font-size:12px;color:#9eb1cf;text-transform:uppercase;letter-spacing:1px}
.value{font-size:25px;font-weight:700;margin-top:10px;overflow-wrap:anywhere}
.activity{font-size:32px;color:#6ee7b7}.bar{height:8px;background:#263653;border-radius:8px;margin-top:12px;overflow:hidden}
#confidenceBar{height:100%;width:0;background:#34d399}.foot{padding:18px 2px;color:#9eb1cf;font-size:12px;line-height:1.5}
.pill{display:inline-block;background:#233654;padding:6px 10px;border-radius:20px;font-size:12px}
@media(max-width:420px){.value{font-size:21px}.activity{font-size:26px}}
</style></head><body><header><h1>Human Activity Recognition</h1>
<small>LD6002B Radar · ESP32-S3 · Live monitor</small></header><main class="wrap">
<div class="grid">
<section class="card wide"><div class="label">People detected</div><div class="value" id="people">0 / 3</div></section>
<section class="card"><div class="label">Person 1</div><div class="value activity" id="p0activity">ABSENT</div><small id="p0position">Position: --</small><small id="p0confidence"></small></section>
<section class="card"><div class="label">Person 2</div><div class="value activity" id="p1activity">ABSENT</div><small id="p1position">Position: --</small><small id="p1confidence"></small></section>
<section class="card"><div class="label">Person 3</div><div class="value activity" id="p2activity">ABSENT</div><small id="p2position">Position: --</small><small id="p2confidence"></small></section>
<section class="card"><div class="label">Samples processed</div><div class="value" id="samples">0</div></section>
<section class="card wide"><div class="label">Wi-Fi connection</div><div class="value"><span class="pill">Connected to HAR-Radar</span></div>
<small>Open http://192.168.4.1 on your phone</small></section>
</div><div class="foot">Updates automatically. The activity label appears after a complete 40-frame window. Keep the radar pointed toward the monitored area.</div>
</main><script>
async function refresh(){try{const r=await fetch('/api',{cache:'no-store'});const d=await r.json();
document.getElementById('people').textContent=d.people+' / 3';
for(let i=0;i<3;i++){const p=d.persons[i];
document.getElementById('p'+i+'activity').textContent=p.activity;
document.getElementById('p'+i+'position').textContent=p.active?
 'Position: X '+p.x.toFixed(2)+' m, Y '+p.y.toFixed(2)+' m | Range '+p.distance.toFixed(2)+' m | Angle '+p.angle.toFixed(1)+'°':'Position: --';
document.getElementById('p'+i+'confidence').textContent=p.confidence>0?'Confidence: '+(p.confidence*100).toFixed(1)+'%':'';
}
document.getElementById('samples').textContent=d.samples;
}catch(e){document.getElementById('people').textContent='DEVICE OFFLINE';}}
refresh();setInterval(refresh,700);
</script></body></html>
)HTML";

static void sendApi() {
    char json[900];
    int used = snprintf(json, sizeof(json),
      "{\"people\":%u,\"samples\":%lu,\"persons\":[",
      visiblePeople, (unsigned long)totalSamples);
    for (uint8_t i = 0; i < RADAR_MAX_TARGETS; ++i) {
        const PersonState &p = persons[i];
        used += snprintf(json + used, sizeof(json) - used,
          "%s{\"active\":%s,\"activity\":\"%s\","
          "\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,"
          "\"distance\":%.3f,\"angle\":%.2f,\"confidence\":%.4f}",
          i ? "," : "", p.active ? "true" : "false", p.activity,
          p.x, p.y, p.z, p.distance, p.angle, p.confidence);
        if (used >= (int)sizeof(json) - 100) break;
    }
    snprintf(json + used, sizeof(json) - used, "]}");
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
}

static void startWiFiPage() {
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", INDEX_HTML); });
    server.on("/api", HTTP_GET, sendApi);
    server.onNotFound([]() { server.send(404, "text/plain", "Not found"); });
    server.begin();
    Serial.println("Wi-Fi access point started");
    Serial.print("SSID: "); Serial.println(AP_SSID);
    Serial.print("Password: "); Serial.println(AP_PASSWORD);
    Serial.print("Static web IP: http://"); Serial.println(WiFi.softAPIP());
}

static void drawScreen() {
    oled.clearBuffer();
    oled.setFont(u8g2_font_5x8_tf);
    oled.drawStr(0, 8, "HAR RADAR - 3 PERSONS");
    oled.drawHLine(0, 10, 128);
    char line[40];
    snprintf(line, sizeof(line), "Detected: %u/3", visiblePeople);
    oled.drawStr(0, 20, line);
    for (uint8_t i = 0; i < RADAR_MAX_TARGETS; ++i) {
        const PersonState &p = persons[i];
        const int y = 31 + i * 10;
        if (p.active) {
            snprintf(line, sizeof(line), "P%u %-8s X%.1f Y%.1f",
                     i + 1, p.activity, p.x, p.y);
        } else {
            snprintf(line, sizeof(line), "P%u ABSENT", i + 1);
        }
        oled.drawStr(0, y, line);
    }
    oled.sendBuffer();
}

// Assign radar detections to persistent person slots. A cluster ID match is
// preferred; nearest-position matching handles changing cluster IDs. The
// classifier and its feature calculations remain exactly the same per track.
static int findPersonSlot(const RadarTarget &t, bool claimed[RADAR_MAX_TARGETS]) {
    for (int i = 0; i < RADAR_MAX_TARGETS; ++i) {
        if (!claimed[i] && t.cluster_id >= 0 && persons[i].active &&
            persons[i].clusterId == t.cluster_id) return i;
    }
    int best = -1;
    float bestD2 = 1.50f * 1.50f;
    for (int i = 0; i < RADAR_MAX_TARGETS; ++i) {
        if (claimed[i] || !persons[i].active) continue;
        const float dx = persons[i].x - t.x;
        const float dy = persons[i].y - t.y;
        const float d2 = dx * dx + dy * dy;
        if (d2 < bestD2) { bestD2 = d2; best = i; }
    }
    if (best >= 0) return best;
    for (int i = 0; i < RADAR_MAX_TARGETS; ++i)
        if (!claimed[i] && !persons[i].active) return i;
    for (int i = 0; i < RADAR_MAX_TARGETS; ++i)
        if (!claimed[i]) return i;
    return -1;
}

static void handleTargetFrame() {
    bool claimed[RADAR_MAX_TARGETS] = {false, false, false};
    visiblePeople = frame.target_count;
    if (visiblePeople > RADAR_MAX_TARGETS) visiblePeople = RADAR_MAX_TARGETS;

    for (uint8_t i = 0; i < visiblePeople; ++i) {
        const RadarTarget &target = frame.targets[i];
        const int slot = findPersonSlot(target, claimed);
        if (slot < 0) continue;
        claimed[slot] = true;
        PersonState &p = persons[slot];

        // A new occupant in a slot starts with a fresh 40-frame feature window.
        if (!p.active || (p.clusterId != target.cluster_id &&
            (fabsf(p.x - target.x) + fabsf(p.y - target.y)) > 1.50f)) {
            featuresReset(activityTracks[slot]);
            p.confidence = 0.0f;
            strcpy(p.activity, "ANALYZING");
        }
        p.active = true;
        p.clusterId = target.cluster_id;
        p.x = target.x; p.y = target.y; p.z = target.z;
        p.distance = target.distance; p.angle = target.angle_deg;
        p.lastSeen = millis();

        featuresPush(activityTracks[slot], target);
        ++totalSamples;
        if (featuresWindowReady(activityTracks[slot])) {
            float window[HAR_WINDOW][HAR_FEATURES];
            featuresCopyWindow(activityTracks[slot], window);
            const char *predicted = activityPredict(window, &p.confidence);
            strncpy(p.activity, predicted, sizeof(p.activity) - 1);
            p.activity[sizeof(p.activity) - 1] = '\\0';
        } else {
            strcpy(p.activity, "ANALYZING");
            p.confidence = 0.0f;
        }
    }

    // Radar may omit a target for a short interval. Keep its slot briefly to
    // prevent person labels swapping, then mark it absent and reset its window.
    const uint32_t now = millis();
    for (uint8_t i = 0; i < RADAR_MAX_TARGETS; ++i) {
        if (!claimed[i] && persons[i].active && now - persons[i].lastSeen > 1200) {
            persons[i].active = false;
            persons[i].clusterId = -1;
            persons[i].confidence = 0.0f;
            strcpy(persons[i].activity, "ABSENT");
            featuresReset(activityTracks[i]);
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(700);
    Serial.println("\\nHAR Radar + Wi-Fi activity monitor starting");

    Wire.begin(8, 9);
    Wire.setClock(400000);
    oled.begin();
    oled.clearBuffer();
    oled.setFont(u8g2_font_6x10_tf);
    oled.drawStr(0, 15, "HAR RADAR");
    oled.drawStr(0, 31, "Starting Wi-Fi...");
    oled.sendBuffer();

    radarBegin();
    startWiFiPage();
    drawScreen();
    Serial.println("Radar RX=GPIO18 TX=GPIO17; OLED SDA=8 SCL=9");
}

void loop() {
    server.handleClient();

    if (radarReadFrame(frame)) {
        if (frame.type == 0x0100) {
            Serial.print("Radar firmware: ");
            Serial.println(frame.firmware);
        } else if (frame.type == 0x0A04) {
            handleTargetFrame();
            if (millis() - lastDisplay >= 250) {
                lastDisplay = millis();
                drawScreen();
            }
        }
    }

    if (millis() - lastDisplay >= 500) {
        lastDisplay = millis();
        drawScreen();
    }
    if (millis() - lastStatus >= 5000) {
        lastStatus = millis();
        Serial.printf("Valid=%lu Invalid=%lu TargetFrames=%lu People=%u\\n",
                      (unsigned long)radarValidFrames(),
                      (unsigned long)radarInvalidFrames(),
                      (unsigned long)radarTargetFrames(), visiblePeople);
    }
}
