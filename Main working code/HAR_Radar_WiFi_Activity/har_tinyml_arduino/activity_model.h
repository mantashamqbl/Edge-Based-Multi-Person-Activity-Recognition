#pragma once
#include "features.h"
const char *activityPredict(const float window[HAR_WINDOW][HAR_FEATURES],
                            float *confidence);
