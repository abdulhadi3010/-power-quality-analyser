


Given a CSV file containing 1,000 simultaneous samples of a three-phase 50 Hz power supply, the analyser:

- loads every row into a heap-allocated array of `WaveformSample` structs
- computes RMS, peak-to-peak, mean (DC offset), variance, standard deviation, min, max, and a clipping count for each of phases A, B, and C
- checks whether each phase RMS sits within ±10 % of the 230 V nominal
- packs the per-phase health status into a single byte using bitwise flags (clipped, out-of-tolerance, DC-shifted)
- writes the full report to a results file
- supports batch processing across every `.csv` file in a directory

## File structure

| File             | Role                                                                   |
| ---------------- | ---------------------------------------------------------------------- |
| `main.c`         | Entry point. Parses command-line arguments and dispatches to handlers. |
| `io.c` / `io.h`  | CSV loading, row parsing, report writing, batch directory iteration.   |
| `waveform.c` / `waveform.h` | Numerical analysis: RMS, mean, variance (Welford), min/max, peak-to-peak, clipping, tolerance check, status byte, column extraction, Shell sort. |
| `CMakeLists.txt` | Build configuration (C99, links the math library).                    |
| `tests/`         | Test fixtures used to validate edge cases (empty file, header-only file, out-of-tolerance file, malformed file). |

## Building

CLion (or any IDE that reads CMakeLists.txt)

1. Open the project folder in CLion.
2. CLion detects `CMakeLists.txt` automatically and configures the build.
3. From the toolbar, select the `analyser` target and press **Build** (Ctrl+F9), then **Run** (Shift+F10).



## Running

The program accepts three usage forms:

```
analyser FILE [OUT]      analyse FILE; output defaults to results.txt
analyser --batch DIR     analyse every *.csv file in DIR
analyser --help          print usage
```

### Examples

Analyse the supplied dataset:

```
./analyser power_quality_log.csv
```

This writes `results.txt` in the current directory.

Specify a custom output path:

```
./analyser power_quality_log.csv my_report.txt
```

Process every CSV in a folder (one report per input file, written alongside the inputs as `<stem>_results.txt`):

```
./analyser --batch datasets
```

Print the help message:

```
./analyser --help
```

## Output format

A typical `results.txt` for a clean three-phase signal looks like:

```
power-quality report  :  power_quality_log.csv
samples               :  100
window                :  0.0000 .. 0.0198 s  (19.800 ms)
sample rate           :  5000.0 Hz
-------------------------------------------------------

[ phase A ]
  rms               230.0000 V    (nominal 230)
  peak-to-peak      650.5382 V
  min / max      -325.2691  /    325.2691 V
  mean (DC)        -0.000000 V
  variance        52900.0000 V^2
  std dev           230.0000 V
  clip count               2  (threshold 324.9 V)
  in tolerance           YES  (+/- 10 %)
  status        0b00000001  0x01  CLIP
  extremes:     -325.269   +325.269   +324.627   +324.627   -324.627

[ phase B ] ...
[ phase C ] ...
-------------------------------------------------------
totals
  clips (A+B+C)       : 10
  all in tolerance    : yes
  merged status       : 0x01
  verdict             : FAIL - sensor saturation (clipping)
-------------------------------------------------------
```

The status byte uses three bits:

| Bit | Constant       | Meaning                                       |
| --- | -------------- | --------------------------------------------- |
| 0   | `ST_CLIPPED`   | At least one sample magnitude reached 324.9 V |
| 1   | `ST_OUT_TOL`   | Phase RMS outside ±10 % of 230 V              |
| 2   | `ST_DC_SHIFT`  | Mean voltage (DC offset) exceeded 1 V         |

Exit codes: `0` on success, `1` on any error (file not found, no parseable rows, invalid argument, etc.).

## Test fixtures

The `tests/` folder contains the small CSV files used during development to exercise edge cases and forced-failure conditions:

| File                   | Purpose                                                                 |
| ---------------------- | ----------------------------------------------------------------------- |
| `empty.csv`            | Zero-byte file. Verifies graceful handling of empty input.              |
| `header_only.csv`      | Header line, no data rows. Verifies `count_rows()` skips the header.    |
| `out_of_tol.csv`       | Phase A scaled to ~280 V RMS with peaks above 324.9 V. Trips both `ST_CLIPPED` and `ST_OUT_TOL` on phase A while leaving phases B and C nominal. |
| `malformed.csv`        | One row contains a non-numeric token. Verifies warning is logged and valid rows still produce a report. |

To re-run any test:

```
./analyser tests/empty.csv
./analyser tests/header_only.csv
./analyser tests/out_of_tol.csv
./analyser tests/malformed.csv
```

## Constants

Defined in `waveform.h` and used throughout:

| Constant      | Value | Purpose                                            |
| ------------- | ----- | -------------------------------------------------- |
| `NOMINAL_V`   | 230.0 | Nominal RMS phase voltage of the system.           |
| `TOL_PCT`     | 10.0  | Acceptable deviation from nominal RMS, in percent. |
| `CLIP_LEVEL`  | 324.9 | Magnitude threshold for sensor saturation.         |
| `DC_LIMIT`    | 1.0   | Maximum acceptable mean voltage before flagging DC shift. |

These are compile-time constants. Externalising them to a configuration file is listed as a possible future extension in the logbook.
