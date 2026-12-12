# HAR Radar + Wi-Fi Activity Monitor

## What's included
- The original LD6002B radar UART parser and SH1106 OLED project.
- The CSV files from your second ZIP.
- A trained 3-class linear classifier embedded in `har_tinyml_arduino/activity_model.cpp`.
- A phone-friendly web page hosted by the ESP32-S3.
- A static Wi-Fi access-point IP: **192.168.4.1**.

## Phone connection
1. Upload `har_tinyml_arduino/har_tinyml_arduino.ino` using Arduino IDE.
2. Install **U8g2** (olikraus) from Library Manager.
3. Select **ESP32S3 Dev Module** and the correct COM port.
4. On your phone, connect to Wi-Fi **HAR-Radar**.
5. Wi-Fi password: **har12345**.
6. Open a browser and enter **http://192.168.4.1**.
7. The page refreshes live readings automatically. `/api` provides the live JSON values.

The ESP32 runs its own access point; a home router or internet connection is not required.

## Existing wiring retained
- LD6002B TX0 -> ESP32-S3 GPIO18 (UART RX)
- LD6002B RX0 -> ESP32-S3 GPIO17 (UART TX)
- SH1106 OLED SDA -> GPIO8
- SH1106 OLED SCL -> GPIO9
- OLED VCC -> 3.3V; GND -> GND
- Radar power and BOOT1/P19 wiring must follow the verified module pinout.

## Activity model and dataset facts
The supplied second ZIP contains **9 CSV files (1,450 rows)**, not a prebuilt TFLite/model binary. I combined the CSV data and trained the embedded classifier from 40-frame windows. The model recognizes **SITTING, STANDING, WALKING**. `EMPTY` rows are used as no-target/no-person behavior in the live firmware, not as a fourth activity class.

Important data limitation: the supplied recordings contain walking data for participant P1, but no walking recording for participant 2. The dataset is also small and the reported training accuracy is not an independent-person test. Treat the displayed confidence as model confidence, not a guarantee. For reliable use with another person, collect WALK recordings from participant 2 and more sessions, then retrain.

## Retrain later (optional)
On a PC with Python, NumPy, pandas, and scikit-learn installed:
```bash
cd training
python -m pip install numpy pandas scikit-learn
python train_export_model.py --data data --out ../har_tinyml_arduino/activity_model.cpp
```
Then compile and upload the Arduino sketch again.

## Notes
- The classifier waits for 40 radar frames before showing an activity.
- When the radar reports zero targets, the page displays `NO PERSON`.
- The web page is served locally by the ESP32; no external website or cloud service is used.
- Check the serial monitor at 115200 baud for radar parser counters and activity output.


## Three-person display update
The Arduino sketch now maintains three independent person slots. Each detected
radar target is assigned to a slot using the radar cluster ID when available,
then nearest X/Y position matching. Each slot has its own 40-frame feature
buffer and calls the same existing `activityPredict()` model independently.
No model weights, feature calculations, training data, or class logic were
changed. The OLED shows P1/P2/P3 activity and X/Y position; the Wi-Fi page
shows each person's activity, X/Y coordinates, range, angle, and confidence.
Person slots are held for up to 1.2 seconds during brief radar dropouts.
