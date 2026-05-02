#include "waveform.h"
#include <math.h>
#include <stdlib.h>

static const size_t OFF[PH_COUNT] = {
    offsetof(WaveformSample, vA),
    offsetof(WaveformSample, vB),
    offsetof(WaveformSample, vC),
};

static inline double phv(const WaveformSample *s, PhaseIdx p) {
    return *(const double *)((const char *)s + OFF[p]);
}

double wf_rms(const WaveformSample *s, size_t n, PhaseIdx p) {
    if (!s || !n) return 0.0;
    double ss = 0.0;
    for (size_t i = 0; i < n; ++i) {
        double v = phv(s + i, p);
        ss += v * v;
    }
    return sqrt(ss / (double)n);
}

double wf_mean(const WaveformSample *s, size_t n, PhaseIdx p) {
    if (!s || !n) return 0.0;
    double a = 0.0;
    for (size_t i = 0; i < n; ++i) a += phv(s + i, p);
    return a / (double)n;
}

void wf_minmax(const WaveformSample *s, size_t n, PhaseIdx p,
               double *lo, double *hi) {
    if (!lo || !hi) return;
    if (!s || !n) { *lo = *hi = 0.0; return; }
    double mn = phv(s, p), mx = mn;
    for (size_t i = 1; i < n; ++i) {
        double v = phv(s + i, p);
        if      (v < mn) mn = v;
        else if (v > mx) mx = v;
    }
    *lo = mn; *hi = mx;
}

double wf_p2p(const WaveformSample *s, size_t n, PhaseIdx p) {
    double lo, hi;
    wf_minmax(s, n, p, &lo, &hi);
    return hi - lo;
}

size_t wf_clipcount(const WaveformSample *s, size_t n, PhaseIdx p) {
    if (!s) return 0;
    size_t c = 0;
    for (size_t i = 0; i < n; ++i)
        if (fabs(phv(s + i, p)) >= CLIP_LEVEL) ++c;
    return c;
}

int wf_in_tol(double rms) {
    double t = NOMINAL_V * TOL_PCT / 100.0;
    return rms >= NOMINAL_V - t && rms <= NOMINAL_V + t;
}

/* Welford. One pass, no cancellation. */
void wf_moments(const WaveformSample *s, size_t n, PhaseIdx p,
                double *mean_out, double *var_out)
{
    double m = 0.0, M2 = 0.0;
    for (size_t i = 0; i < n; ++i) {
        double x  = phv(s + i, p);
        double d1 = x - m;
        m        += d1 / (double)(i + 1);
        M2       += d1 * (x - m);
    }
    if (mean_out) *mean_out = m;
    if (var_out)  *var_out  = n ? M2 / (double)n : 0.0;
}

uint8_t wf_status(const PhaseStats *ps) {
    uint8_t b = 0;
    if (ps->clips)                 b |= ST_CLIPPED;
    if (!ps->tolerated)            b |= ST_OUT_TOL;
    if (fabs(ps->mean) > DC_LIMIT) b |= ST_DC_SHIFT;
    return b;
}

PhaseStats wf_analyse(const WaveformSample *s, size_t n, PhaseIdx p) {
    PhaseStats ps = {0};
    wf_moments(s, n, p, &ps.mean, &ps.var);
    ps.sd        = sqrt(ps.var);
    ps.rms       = wf_rms(s, n, p);
    wf_minmax(s, n, p, &ps.lo, &ps.hi);
    ps.p2p       = ps.hi - ps.lo;
    ps.clips     = wf_clipcount(s, n, p);
    ps.tolerated = wf_in_tol(ps.rms);
    ps.status    = wf_status(&ps);
    return ps;
}

double *wf_column(const WaveformSample *s, size_t n, PhaseIdx p) {
    if (!s || !n) return NULL;
    double *c = malloc(n * sizeof *c);
    if (!c) return NULL;
    for (size_t i = 0; i < n; ++i) c[i] = phv(s + i, p);
    return c;
}

/* Shell sort, Ciura's gaps. Insertion sort is what you get at gap=1. */
void wf_shellsort_abs(double *a, size_t n) {
    if (!a || n < 2) return;
    static const size_t GAPS[] = { 701, 301, 132, 57, 23, 10, 4, 1 };
    for (size_t gi = 0; gi < sizeof GAPS / sizeof GAPS[0]; ++gi) {
        size_t gap = GAPS[gi];
        if (gap >= n) continue;
        for (size_t i = gap; i < n; ++i) {
            double cur = a[i], mag = fabs(cur);
            size_t j   = i;
            while (j >= gap && fabs(*(a + j - gap)) < mag) {
                *(a + j) = *(a + j - gap);
                j -= gap;
            }
            *(a + j) = cur;
        }
    }
}
