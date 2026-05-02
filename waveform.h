#ifndef WAVEFORM_H
#define WAVEFORM_H

#include <stddef.h>
#include <stdint.h>

#define NOMINAL_V    230.0
#define TOL_PCT       10.0
#define CLIP_LEVEL   324.9
#define DC_LIMIT       1.0

/* Health bits packed into PhaseStats.status. */
typedef enum {
    ST_OK       = 0,
    ST_CLIPPED  = 1u << 0,
    ST_OUT_TOL  = 1u << 1,
    ST_DC_SHIFT = 1u << 2
} StatusBit;

/* One CSV row. Fields kept short; the parser is positional. */
typedef struct {
    double t;                /* s                 */
    double vA, vB, vC;       /* V                 */
    double cur;              /* A                 */
    double hz;               /* Hz                */
    double pf;               /* ratio 0..1        */
    double thd;              /* %                 */
} WaveformSample;

typedef struct {
    double  rms, p2p, mean, var, sd, lo, hi;
    size_t  clips;
    int     tolerated;
    uint8_t status;
} PhaseStats;

typedef enum { PH_A, PH_B, PH_C, PH_COUNT } PhaseIdx;

/* --- primitives --- */
double     wf_rms       (const WaveformSample *s, size_t n, PhaseIdx p);
double     wf_p2p       (const WaveformSample *s, size_t n, PhaseIdx p);
double     wf_mean      (const WaveformSample *s, size_t n, PhaseIdx p);
void       wf_minmax    (const WaveformSample *s, size_t n, PhaseIdx p,
                         double *lo, double *hi);
size_t     wf_clipcount (const WaveformSample *s, size_t n, PhaseIdx p);
int        wf_in_tol    (double rms);

/* Welford one-pass mean + population variance. */
void       wf_moments   (const WaveformSample *s, size_t n, PhaseIdx p,
                         double *mean_out, double *var_out);

uint8_t    wf_status    (const PhaseStats *ps);
PhaseStats wf_analyse   (const WaveformSample *s, size_t n, PhaseIdx p);

/* Heap copy of one phase column. Caller frees. */
double    *wf_column    (const WaveformSample *s, size_t n, PhaseIdx p);

/* In-place shellsort, descending by |v|. Ciura gap sequence. */
void       wf_shellsort_abs(double *a, size_t n);

#endif
