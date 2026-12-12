# Methodology

The proposed framework follows an edge-based TinyML workflow for multi-person activity recognition.

## Data Collection

Activity data was collected using the HLK-LD6002B radar. The radar tracked up to three people and recorded:

- X position
- Y position
- Z position
- Doppler value

Data was collected for the following activities:

- Sitting
- Standing
- Walking
- Empty Scene

The radar was mounted at a height of 1.2 meters with a detection range of 5 meters and ±60° field of view.

## Feature Engineering

Each target track was divided into 40-frame windows.

The following six features were extracted:

- X coordinate
- Y coordinate
- Z coordinate
- Doppler value
- Horizontal speed
- Change in height (Δz)

The extracted features were normalized using z-score normalization.

## Model Development

A lightweight 1D Convolutional Neural Network (1D-CNN) was developed.

Architecture:

- Conv1D Layer
- Max Pooling
- Conv1D Layer
- Global Average Pooling
- Dense Layer
- Softmax Output Layer

The model contains approximately 3,252 parameters and is optimized for TinyML deployment.

## Quantization

The trained model was converted into an int8 TensorFlow Lite format and deployed on the ESP32-S3. This reduced memory usage while maintaining classification performance.

## Deployment

The complete pipeline operates on-device:

Radar → Feature Extraction → TinyML Inference → OLED Display

No cloud connectivity is required during operation.
