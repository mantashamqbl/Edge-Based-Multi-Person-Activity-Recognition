# Hardware Components

The proposed system uses three main hardware components to perform real-time multi-person activity recognition.

## 1. HLK-LD6002B 60 GHz mmWave Radar

The HLK-LD6002B is a 60 GHz FMCW millimetre-wave radar module capable of tracking up to three people simultaneously. The radar provides processed target information including:

- X coordinate
- Y coordinate
- Z coordinate
- Doppler information

The radar operates without cameras and therefore preserves user privacy.

## 2. ESP32-S3

The ESP32-S3 microcontroller performs:

- Feature extraction
- TinyML inference
- Data processing
- OLED display control

The trained quantized neural network runs directly on the ESP32-S3 using TensorFlow Lite for Microcontrollers.

## 3. SSD1306 OLED Display

The OLED display provides real-time information including:

- Person ID
- Activity prediction
- Position
- Confidence score

The display communicates with the ESP32-S3 using the I2C interface.

## Hardware Architecture

The radar transmits processed tracking data to the ESP32-S3 through UART. The ESP32-S3 performs TinyML inference and displays the recognized activity on the OLED display.
