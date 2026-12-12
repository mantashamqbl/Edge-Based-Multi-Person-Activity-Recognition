## System Architecture

The system consists of three major components:

1. HLK-LD6002B 60 GHz FMCW radar
2. ESP32-S3 microcontroller
3. SSD1306 OLED display

The radar detects and tracks up to three people simultaneously and transmits coordinates and Doppler information to the ESP32-S3. The microcontroller performs feature extraction and TinyML inference before displaying the predicted activity on the OLED display.

The entire pipeline operates locally without a cloud connection.
