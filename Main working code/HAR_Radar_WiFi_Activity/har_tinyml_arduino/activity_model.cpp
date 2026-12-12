#include "activity_model.h"
#include <math.h>

// Generated from the uploaded HAR CSV files.
// Features: window mean(x,y,z,doppler,speed,dz), then window std of same.
static const float FEATURE_MEAN[] = {
  -0.443005125f, -0.0558924622f, 2.15353774f, 0.220352562f,
  0.393030486f, 0.00106458304f, 0.169509268f, 0.0623319059f,
  0.172218231f, 0.575880298f, 0.466048988f, 0.128851792f
};
static const float FEATURE_SCALE[] = {
  0.272597263f, 0.145247844f, 0.39701448f, 0.546393727f,
  0.173829824f, 0.00970527546f, 0.14078857f, 0.0316643989f,
  0.107491526f, 0.377696637f, 0.184786573f, 0.0491410719f
};
static const float CLASS_WEIGHTS[] = {
  0.127290477f, 0.98686609f, -0.132459361f, 0.111487247f,
  -0.446543421f, 0.0223789445f, -0.0713429016f, -0.36566494f,
  -0.492823938f, -0.0511375949f, -0.47126098f, -0.898327831f,
  -0.281490443f, -0.813847449f, 0.330721013f, -0.315611693f,
  -0.0695966165f, -0.00661305665f, -0.462176453f, 0.306307992f,
  -0.0286523569f, -0.618733023f, 0.0437954116f, 0.315392382f,
  0.154199965f, -0.173018641f, -0.198261652f, 0.204124447f,
  0.516140037f, -0.0157658879f, 0.533519355f, 0.0593569485f,
  0.521476295f, 0.669870618f, 0.427465569f, 0.582935449f
};
static const float CLASS_BIAS[] = {
  0.235310432f, 1.22289582f, -1.45820625f
};

const char *activityPredict(const float window[HAR_WINDOW][HAR_FEATURES],
                            float *confidence) {
    float f[12] = {0};
    for (int i = 0; i < HAR_WINDOW; ++i) {
        for (int j = 0; j < HAR_FEATURES; ++j) f[j] += window[i][j];
    }
    for (int j = 0; j < HAR_FEATURES; ++j) f[j] /= HAR_WINDOW;
    for (int i = 0; i < HAR_WINDOW; ++i) {
        for (int j = 0; j < HAR_FEATURES; ++j) {
            float d = window[i][j] - f[j];
            f[HAR_FEATURES + j] += d * d;
        }
    }
    for (int j = 0; j < HAR_FEATURES; ++j) {
        f[HAR_FEATURES + j] = sqrtf(f[HAR_FEATURES + j] / HAR_WINDOW);
    }

    float z[12];
    for (int j = 0; j < 12; ++j) {
        float scale = FEATURE_SCALE[j];
        if (scale < 1e-6f) scale = 1.0f;
        z[j] = (f[j] - FEATURE_MEAN[j]) / scale;
    }

    float logits[3];
    for (int c = 0; c < 3; ++c) {
        logits[c] = CLASS_BIAS[c];
        for (int j = 0; j < 12; ++j)
            logits[c] += CLASS_WEIGHTS[c * 12 + j] * z[j];
    }

    int best = 0;
    for (int c = 1; c < 3; ++c)
        if (logits[c] > logits[best]) best = c;

    float maxLogit = logits[best];
    float sum = 0.0f;
    for (int c = 0; c < 3; ++c) sum += expf(logits[c] - maxLogit);
    if (confidence) *confidence = 1.0f / sum;

    static const char *names[3] = {"SITTING", "STANDING", "WALKING"};
    return names[best];
}
