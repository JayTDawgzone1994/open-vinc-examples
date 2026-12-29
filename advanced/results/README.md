# Local frame latency sample

Two sequential runs per combination on Windows x64, AMD Ryzen 7 5700X3D, MSVC 19.51, Ninja Release, CPython 3.13.12. The framework gitlink is `868c951`. See [measure.py](../measure.py) and the actual `frameCamera` and `frameViewer` modules in this revision. These are example observations, not cross-language rankings or bounds.

The first run is in `native.csv` and `python.csv`. The independent repeat uses `repeat-native.csv` and `repeat-python.csv`. Both used exactly the same modules and arguments. The second run included a stricter check of the final timeout counter. Compute percentiles separately for each run.

Build the two Apps as in the [example project](../../README.md), using Release for both. From the project root in PowerShell (choose fresh filenames):

```powershell
py -3.13 advanced/measure.py build/lab/app/Vinc.exe build/sample-cpp.csv
py -3.13 advanced/measure.py build/lab-python/app/Vinc.exe build/sample-python.csv --python .venv/Scripts/python.exe
```

Each case starts a fresh local App and verifies dimensions and corner markers. Use 512 × 512 bytes of pixels, eight 2 MiB slots, a 50 ms reader wait limit and 10 warm-up frames at 10 ms intervals. Then request a 5 ms gap between 200 publications. Scheduling and filling add time. Actual rates may differ. The two modes are ordinary copy and dedicated read loan.

Start after filling, immediately before push or commit. Stop at entry to the receiving routine, before validation. Includes transfer and scheduling. Excludes reservation, filling and downstream processing. Only subtract compatible monotonic timestamps within the same runtime on this machine. Print records after the burst. The CSV contains sequences 11 through 210. Sort each group and take one-based ranks 100 and 198 for P50 and P99. Divide nanoseconds by 1000 for microseconds.

All sixteen cases received 200/200 measured frames, no invalid frames, no lost frames and no writer timeouts. Total reader wait was 0 ns including warm-up. The script also saves local transcripts alongside the requested CSV. With only 200 samples, a few scheduling delays can move the tail considerably.
