// Chooses which decoded frame to show on a screen refresh.
#pragma once

namespace vt {

// `pts` holds the n frames waiting to be shown, in any order; `dur` is how long one lasts. Returns the index to show, or -1
// when none is due yet. Frames older than the chosen one are lost.
//
// One frame late is normal: the clock wavers and that must not cost a frame. A 60.00 fps video on the 59.94 Hz screen slowly
// falls behind, and jumping to the newest frame lost two at once every 30 s; skipping a single one every 17 s shows less.
inline int pick_frame(const double* pts, int n, double pos, double dur) {
    int oldest = -1, second = -1, newest = -1;
    for (int i = 0; i < n; i++) {
        if (pts[i] > pos + 0.008) continue;
        if (newest < 0 || pts[i] > pts[newest]) newest = i;
        if (oldest < 0 || pts[i] < pts[oldest]) second = oldest, oldest = i;
        else if (second < 0 || pts[i] < pts[second]) second = i;
    }
    if (newest < 0) return -1;
    const double late = pts[newest] - pts[oldest];
    if (late < 1.5 * dur) return oldest;
    if (late < 3.5 * dur) return second;
    return newest;  // really late, after a hitch: catch up at once
}

}  // namespace vt
