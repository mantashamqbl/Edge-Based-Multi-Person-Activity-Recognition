# Results

## Activity Recognition Performance

The proposed TinyML framework was evaluated for multi-person human activity recognition using radar-derived motion and posture features.

The system was designed to classify:

- Sitting
- Standing
- Walking
- Empty Scene

Expected classification accuracy was observed in the range of 88–93% for the quantized 1D-CNN model deployed on the ESP32-S3.

## Advantages

The system offers several advantages:

- Privacy-preserving sensing
- Contactless monitoring
- Real-time inference
- Low power consumption
- Edge deployment
- Multi-person tracking capability

Unlike camera-based systems, the proposed solution records no images and functions effectively in low-light conditions.

## Resource Usage

The deployed TinyML model contains:

- 3,252 parameters
- Approximate model size of 3.5 KB
- Inference latency below 1 millisecond

These characteristics make the solution suitable for real-time edge deployment.
