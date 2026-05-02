#include "io.h"
#include "waveform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dirent.h>

#define LBUF 512

static int blank(const char *s) {
    for (; *s; ++s)
        if (*s != ' ' && *s != '\t' && *s != '\r' && *s != '\n') return 0;
    return 1;
}

/* Walk file, count non-blank data rows, rewind. */
static size_t count_rows(FILE *f) {
    char b[LBUF];
    size_t n = 0;
    int ln = 0;
    while (fgets(b, sizeof b, f)) {
        ++ln;
        if (ln == 1) continue;          /* header */
        if (!blank(b)) ++n;
    }
    rewind(f);
    return n;
}

/* Positional parse. Returns 1 on success. */
static int parse_row(char *line, WaveformSample *out) {
    double *dst[8] = {
        &out->t,  &out->vA, &out->vB, &out->vC,
        &out->cur,&out->hz, &out->pf, &out->thd,
    };
    char *p = line, *e;
    for (int k = 0; k < 8; ++k) {
        *dst[k] = strtod(p, &e);
        if (e == p) return 0;
        p = e;
        if (k < 7) {
            while (*p == ' ' || *p == '\t') ++p;
            if (*p != ',') return 0;
            ++p;
        }
    }
    return 1;
}

WaveformSample *io_load(const char *path, size_t *n_out) {
    if (!path || !n_out) return NULL;
    *n_out = 0;

    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "[io] cannot open '%s'\n", path); return NULL; }

    size_t n = count_rows(f);
    if (!n) {
        fprintf(stderr, "[io] '%s' has no data rows\n", path);
        fclose(f);
        return NULL;
    }

    WaveformSample *buf = malloc(n * sizeof *buf);
    if (!buf) { fclose(f); fprintf(stderr, "[io] OOM\n"); return NULL; }

    char b[LBUF];
    if (!fgets(b, sizeof b, f)) {       /* eat header */
        free(buf); fclose(f);
        fprintf(stderr, "[io] header read failed on '%s'\n", path);
        return NULL;
    }

    size_t ok = 0;
    int ln = 1;
    while (ok < n && fgets(b, sizeof b, f)) {
        ++ln;
        if (blank(b)) continue;
        if (parse_row(b, buf + ok)) ++ok;   /* pointer arith */
        else fprintf(stderr, "[io] %s:%d malformed\n", path, ln);
    }
    fclose(f);

    if (!ok) {
        free(buf);
        fprintf(stderr, "[io] '%s' had no parseable rows\n", path);
        return NULL;
    }
    *n_out = ok;
    return buf;
}

static void bits8(uint8_t v, char *d) {
    for (int i = 0; i < 8; ++i) d[i] = ((v >> (7 - i)) & 1u) ? '1' : '0';
    d[8] = 0;
}

static void rule(FILE *f) {
    fputs("-------------------------------------------------------\n", f);
}

static void emit_phase(FILE *f, char tag, const PhaseStats *ps,
                       const WaveformSample *s, size_t n, PhaseIdx p)
{
    fprintf(f, "\n[ phase %c ]\n", tag);
    fprintf(f, "  rms           %12.4f V    (nominal %.0f)\n", ps->rms, NOMINAL_V);
    fprintf(f, "  peak-to-peak  %12.4f V\n", ps->p2p);
    fprintf(f, "  min / max     %10.4f  /  %10.4f V\n", ps->lo, ps->hi);
    fprintf(f, "  mean (DC)     %12.6f V\n", ps->mean);
    fprintf(f, "  variance      %12.4f V^2\n", ps->var);
    fprintf(f, "  std dev       %12.4f V\n", ps->sd);
    fprintf(f, "  clip count    %12zu  (threshold %.1f V)\n", ps->clips, CLIP_LEVEL);
    fprintf(f, "  in tolerance  %12s  (+/- %.0f %%)\n",
            ps->tolerated ? "YES" : "NO", TOL_PCT);

    char b[9]; bits8(ps->status, b);
    fprintf(f, "  status        0b%s  0x%02X", b, ps->status);
    if (ps->status & ST_CLIPPED)  fputs("  CLIP",    f);
    if (ps->status & ST_OUT_TOL)  fputs("  OFF-TOL", f);
    if (ps->status & ST_DC_SHIFT) fputs("  DC",      f);
    fputc('\n', f);

    double *col = wf_column(s, n, p);
    if (col) {
        wf_shellsort_abs(col, n);
        size_t k = n < 5 ? n : 5;
        fprintf(f, "  extremes:    ");
        for (size_t i = 0; i < k; ++i)
            fprintf(f, "%+9.3f%s", col[i], i + 1 < k ? "  " : "\n");
        free(col);
    }
}

int io_write(const char *path, const char *src,
             const WaveformSample *s, size_t n,
             const PhaseStats *a, const PhaseStats *b, const PhaseStats *c)
{
    FILE *f = fopen(path, "w");
    if (!f) { fprintf(stderr, "[io] cannot write '%s'\n", path); return 1; }

    fprintf(f, "power-quality report  :  %s\n", src ? src : "?");
    fprintf(f, "samples               :  %zu\n", n);
    if (n >= 2) {
        double dt = s[1].t - s[0].t;
        fprintf(f, "window                :  %.4f .. %.4f s  (%.3f ms)\n",
                s[0].t, s[n - 1].t, 1000.0 * (s[n - 1].t - s[0].t));
        if (dt > 0.0)
            fprintf(f, "sample rate           :  %.1f Hz\n", 1.0 / dt);
    }
    rule(f);

    emit_phase(f, 'A', a, s, n, PH_A);
    emit_phase(f, 'B', b, s, n, PH_B);
    emit_phase(f, 'C', c, s, n, PH_C);

    rule(f);
    size_t tc = a->clips + b->clips + c->clips;
    int    ok = a->tolerated && b->tolerated && c->tolerated;
    uint8_t m = a->status | b->status | c->status;

    fprintf(f, "totals\n");
    fprintf(f, "  clips (A+B+C)       : %zu\n", tc);
    fprintf(f, "  all in tolerance    : %s\n", ok ? "yes" : "no");
    fprintf(f, "  merged status       : 0x%02X\n", m);

    const char *v;
    if      (!m)                v = "nominal";
    else if (m & ST_CLIPPED)    v = "FAIL - sensor saturation (clipping)";
    else if (m & ST_OUT_TOL)    v = "FAIL - rms outside +/-10%";
    else                        v = "review - non-critical flag set";
    fprintf(f, "  verdict             : %s\n", v);
    rule(f);

    fclose(f);
    return 0;
}

int io_run_file(const char *in, const char *out) {
    if (!in || !out) return 1;
    size_t n = 0;
    WaveformSample *s = io_load(in, &n);
    if (!s) return 1;

    PhaseStats a = wf_analyse(s, n, PH_A);
    PhaseStats b = wf_analyse(s, n, PH_B);
    PhaseStats c = wf_analyse(s, n, PH_C);

    int rc = io_write(out, in, s, n, &a, &b, &c);
    free(s);
    return rc;
}

static int ends_csv(const char *name) {
    size_t L = strlen(name);
    if (L < 4) return 0;
    return name[L-4] == '.'
        && (name[L-3] == 'c' || name[L-3] == 'C')
        && (name[L-2] == 's' || name[L-2] == 'S')
        && (name[L-1] == 'v' || name[L-1] == 'V');
}

int io_run_dir(const char *dir) {
    if (!dir) return 1;
    DIR *d = opendir(dir);
    if (!d) { fprintf(stderr, "[io] cannot open dir '%s'\n", dir); return 1; }

    int rc_all = 0, ok = 0;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (!ends_csv(de->d_name)) continue;

        size_t dl = strlen(dir), nl = strlen(de->d_name);
        char *ip = malloc(dl + nl + 2);
        if (!ip) { rc_all = 1; continue; }
        snprintf(ip, dl + nl + 2, "%s/%s", dir, de->d_name);

        char *op = malloc(dl + nl + 16);
        if (!op) { free(ip); rc_all = 1; continue; }
        snprintf(op, dl + nl + 16, "%s/%.*s_results.txt",
                 dir, (int)(nl - 4), de->d_name);

        printf("[*] %s\n    -> %s\n", ip, op);
        int rc = io_run_file(ip, op);
        if (rc) rc_all = rc; else ++ok;
        free(ip); free(op);
    }
    closedir(d);
    printf("[done] %d file(s) processed\n", ok);
    return rc_all;
}
