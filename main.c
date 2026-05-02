#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "io.h"

static int cmd_help (int argc, char **argv);
static int cmd_batch(int argc, char **argv);
static int cmd_run  (int argc, char **argv);

struct Cmd { const char *key; int (*fn)(int,char**); };

static const struct Cmd TABLE[] = {
    { "--batch", cmd_batch },
    { "--help",  cmd_help  },
    { "-h",      cmd_help  },
    { NULL, NULL }
};

static int is_dir(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int cmd_help(int argc, char **argv) {
    (void)argc; (void)argv;
    fputs(
        "usage:\n"
        "  analyser FILE [OUT]          analyse FILE (OUT defaults to results.txt)\n"
        "  analyser --batch DIR         every *.csv in DIR\n"
        "  analyser --help              this\n",
        stderr);
    return 0;
}

static int cmd_batch(int argc, char **argv) {
    if (argc < 3)             { fputs("--batch needs DIR\n",  stderr); return 1; }
    if (!is_dir(argv[2]))     { fprintf(stderr, "not a dir: %s\n", argv[2]); return 1; }
    return io_run_dir(argv[2]);
}

static int cmd_run(int argc, char **argv) {
    const char *in  = argv[1];
    const char *out = argc >= 3 ? argv[2] : "results.txt";
    if (is_dir(in)) { fprintf(stderr, "'%s' is a dir; use --batch\n", in); return 1; }
    int rc = io_run_file(in, out);
    if (!rc) printf("wrote %s\n", out);
    return rc;
}

int main(int argc, char **argv) {
    /* Keep decimal point sane no matter where we're run. */
    setlocale(LC_NUMERIC, "C");

    if (argc < 2) { cmd_help(argc, argv); return 1; }

    for (const struct Cmd *c = TABLE; c->key; ++c)
        if (!strcmp(argv[1], c->key)) return c->fn(argc, argv);

    return cmd_run(argc, argv);
}
