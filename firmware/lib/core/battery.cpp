#include "battery.h"

namespace {

struct Knot {
    int mv;
    int pct;
};

// From highest to lowest voltage.
constexpr Knot kCurve[] = {
    {4200, 100}, {4000, 80}, {3800, 55}, {3700, 35}, {3600, 15}, {3400, 0},
};
constexpr int kKnots = sizeof(kCurve) / sizeof(kCurve[0]);

}  // namespace

int battery_percent(int millivolts) {
    if (millivolts >= kCurve[0].mv) return kCurve[0].pct;
    if (millivolts <= kCurve[kKnots - 1].mv) return kCurve[kKnots - 1].pct;
    for (int i = 1; i < kKnots; ++i) {
        const Knot& hi = kCurve[i - 1];
        const Knot& lo = kCurve[i];
        if (millivolts >= lo.mv) {
            const int span_mv = hi.mv - lo.mv;
            const int num = (millivolts - lo.mv) * (hi.pct - lo.pct);
            return lo.pct + (num + span_mv / 2) / span_mv;  // round to nearest
        }
    }
    return 0;  // unreachable
}

bool battery_on_external_power(int millivolts) { return millivolts > 4250; }
