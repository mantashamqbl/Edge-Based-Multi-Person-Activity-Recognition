#!/usr/bin/env python3
"""Train/export the 3-class LD6002B activity model from the supplied CSV files."""
import argparse
from pathlib import Path
import numpy as np
import pandas as pd
from sklearn.preprocessing import StandardScaler
from sklearn.linear_model import LogisticRegression

WINDOW = 40
HOP = 5
LABELS = {"SIT", "STAND", "WALK"}

def c_array(name, values):
    values = np.asarray(values).reshape(-1)
    lines = []
    for i in range(0, len(values), 4):
        lines.append("  " + ", ".join(f"{float(v):.9g}f" for v in values[i:i+4]) + ",")
    return f"static const float {name}[] = {{\\n" + "\\n".join(lines) + "\\n};\\n"

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default="data")
    ap.add_argument("--out", default="../har_tinyml_arduino/activity_model.cpp")
    args = ap.parse_args()
    files = sorted(Path(args.data).glob("*.csv"))
    if not files:
        raise SystemExit(f"No CSV files found in {args.data}")

    X, y = [], []
    for path in files:
        df = pd.read_csv(path).sort_values("timestamp_iso")
        required = {"timestamp_iso","activity_label","x_m","y_m","z_m","doppler"}
        if not required.issubset(df.columns):
            raise SystemExit(f"{path.name}: missing columns {required-set(df.columns)}")
        frames = []
        for ts, g in df.groupby("timestamp_iso", sort=True):
            label = str(g.activity_label.iloc[0]).upper()
            if label not in LABELS:
                continue
            p = g[["x_m","y_m","z_m","doppler"]].fillna(0).to_numpy(np.float32).mean(axis=0)
            frames.append((pd.to_datetime(ts), label, p))
        rows = []
        for i, (ts, label, p) in enumerate(frames):
            if i == 0:
                speed = dz = 0.0
            else:
                prev_ts, _, prev = frames[i-1]
                dt = max((ts-prev_ts).total_seconds(), 0.001)
                dx, dy, dzv = p[:3]-prev[:3]
                speed = float(np.sqrt(dx*dx+dy*dy+dzv*dzv)/dt)
                dz = float(dzv)
            rows.append((label, np.array([*p, speed, dz], dtype=np.float32)))
        for start in range(0, len(rows)-WINDOW+1, HOP):
            chunk = rows[start:start+WINDOW]
            labels = {r[0] for r in chunk}
            if len(labels) != 1:
                continue
            a = np.stack([r[1] for r in chunk])
            X.append(np.r_[a.mean(axis=0), a.std(axis=0)])
            y.append(chunk[0][0])

    X = np.asarray(X, dtype=np.float32)
    y = np.asarray(y)
    if len(X) < 3 or len(set(y)) != 3:
        raise SystemExit("Need at least one 40-frame window for each of SIT, STAND and WALK.")
    scaler = StandardScaler().fit(X)
    model = LogisticRegression(max_iter=3000, class_weight="balanced", C=0.5)
    model.fit(scaler.transform(X), y)
    cpp = '#include "activity_model.h"\\n#include <math.h>\\n'
    cpp += c_array("FEATURE_MEAN", scaler.mean_)
    cpp += c_array("FEATURE_SCALE", scaler.scale_)
    cpp += c_array("CLASS_WEIGHTS", model.coef_)
    cpp += c_array("CLASS_BIAS", model.intercept_)
    cpp += r"""
const char *activityPredict(const float window[HAR_WINDOW][HAR_FEATURES], float *confidence) {
    float f[12] = {0};
    for (int i=0;i<HAR_WINDOW;i++) for (int j=0;j<HAR_FEATURES;j++) f[j]+=window[i][j];
    for (int j=0;j<6;j++) f[j]/=HAR_WINDOW;
    for (int i=0;i<HAR_WINDOW;i++) for (int j=0;j<6;j++) {
        float d=window[i][j]-f[j]; f[6+j]+=d*d;
    }
    for (int j=0;j<6;j++) f[6+j]=sqrtf(f[6+j]/HAR_WINDOW);
    float z[12]; for(int j=0;j<12;j++){float s=FEATURE_SCALE[j];if(s<1e-6f)s=1.0f;z[j]=(f[j]-FEATURE_MEAN[j])/s;}
    float logits[3];for(int c=0;c<3;c++){logits[c]=CLASS_BIAS[c];for(int j=0;j<12;j++)logits[c]+=CLASS_WEIGHTS[c*12+j]*z[j];}
    int best=0;for(int c=1;c<3;c++)if(logits[c]>logits[best])best=c;
    float sum=0,maxv=logits[best];for(int c=0;c<3;c++)sum+=expf(logits[c]-maxv);
    if(confidence)*confidence=1.0f/sum;
    static const char *names[3]={"SITTING","STANDING","WALKING"};return names[best];
}
"""
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text(cpp)
    print(f"Windows: {len(X)} | classes: {dict(zip(*np.unique(y, return_counts=True)))}")
    print(f"Training accuracy (not an independent test): {model.score(scaler.transform(X), y):.3f}")
    print(f"Exported: {args.out}")

if __name__ == "__main__":
    main()
