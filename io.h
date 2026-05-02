#ifndef IO_H
#define IO_H

#include <stddef.h>
#include "waveform.h"

/* Read CSV into heap array. *n receives count. NULL on error. */
WaveformSample *io_load(const char *path, size_t *n);

/* Full report covering all three phases. 0 on success. */
int io_write(const char *path, const char *src,
             const WaveformSample *s, size_t n,
             const PhaseStats *a, const PhaseStats *b, const PhaseStats *c);

/* load + analyse + write. */
int io_run_file(const char *in, const char *out);

/* Every *.csv in dir -> <stem>_results.txt alongside. */
int io_run_dir (const char *dir);

#endif
