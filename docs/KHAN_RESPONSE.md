# Gain-ghis Khan response and headroom

Moving from 4× to 8× and then to 16× reduced the error in all six comparisons against the 32× reference. The 16× mastering setting gave the closest match, especially on bright inputs with high Drive, Heat and Beyond. At the most severe single-tone setting, off-harmonic residue fell by about 26 dB from 4× to 8× and by a further 19 dB at 16×. Some foldback remains.

## What was measured

[KhanResponse.cpp](../Tests/KhanResponse.cpp) runs the actual [Khan](../Source/Khan.h) processor at multiples of 48 kHz. The probe goes directly into the pedal. With Valves on, the test includes both triodes and the independent phase-inverted path when Beyond is active. The reported output is the wet signal just before downsampling. These tests exclude the JUCE conversion filters, input conditioning, FM, post-EQ, Blend, Match and Output. The 32× run is a higher-rate calculation of the same model. It cannot establish agreement with a physical tube or pedal.

### In-band convergence

The test generates the same continuous-time probe at 192, 384, 768 and 1,536 kHz. Each capture spans 32,768 base-rate frames, about 683 ms. Steady probes use a full capture of warmup first. The burst starts from rest and uses a 0.5 ms raised-cosine onset and a 47 ms exponential decay. A periodic Hann window and a Fourier transform at each rate give a common set of frequency bins. Only bins between 20 Hz and 20 kHz contribute. This projection avoids folding out-of-band content into the comparison.

Each error in dBr is 10 log₁₀ of the summed squared complex spectral difference divided by the summed reference power in that band. No gain, delay or phase correction is fitted. The result includes frequency warping, nonlinear state differences and aliasing. More negative is better.

| Probe | Input peak scale | Drive / Tone / Heat / Beyond (%) | 4× vs 32× | 8× vs 32× | 16× vs 32× |
|---|---:|---|---:|---:|---:|
| 1,000.49 Hz | 0.25 | 30 / 50 / 45 / 0 | −70.01 | −82.45 | −96.43 |
| 9,657.71 Hz, Horde core | 0.125 | 87 / 55 / 82 / 68 | −36.15 | −47.92 | −61.74 |
| 9,657.71 Hz | 0.5 | 100 / 100 / 100 / 0 | −32.66 | −53.80 | −64.91 |
| 9,657.71 Hz, Beyond | 0.5 | 100 / 100 / 100 / 100 | −28.73 | −44.46 | −57.27 |
| 4,349.12 + 14,061.04 Hz | 0.5 | 100 / 100 / 100 / 100 | −29.04 | −46.40 | −60.71 |
| 186.04 + 3,104.00 Hz burst | 1 | 100 / 100 / 100 / 100 | −46.13 | −57.82 | −71.38 |

Two-tone probes split the listed scale equally between the components. The single-tone tests also measure energy outside the fundamental and its exact harmonics, excluding the two neighbouring bins of each Hann-windowed line. The table gives this energy relative to total in-band energy at each rate, in dBr. This metric includes any settling and numerical residue. It misses aliases that happen to land on a harmonic. Values below −150 dBr are grouped at the test's measurement floor.

| Single-tone probe | 4× | 8× | 16× | 32× |
|---|---:|---:|---:|---:|
| 1,000.49 Hz, default | −135.77 | < −150 | < −150 | < −150 |
| 9,657.71 Hz, Horde core | −53.08 | −76.44 | −110.39 | < −150 |
| 9,657.71 Hz, Beyond off | −34.09 | −60.26 | −79.85 | −110.51 |
| 9,657.71 Hz, Beyond full | −32.14 | −58.35 | −77.55 | −107.98 |

## Headroom

The separate headroom and timing runs cover 4× and 8× only. One second of stereo input uses opposite polarities and four equal segments at 80 Hz, 1 kHz, 8.8 kHz and an equal mix of 5.2 and 11.8 kHz. Both paths use maximum Drive and Tone. The valve path also uses maximum Heat and Beyond. Each cell below is the largest absolute oversampled output in dBFS across both channels.

| Input peak scale in dBFS | Valves + Beyond 4× | Valves + Beyond 8× | Pedal only 4× | Pedal only 8× |
|---:|---:|---:|---:|---:|
| −18.06 | −3.70 | −3.66 | −7.68 | −7.68 |
| −6.02 | −3.01 | −3.00 | −3.89 | −3.89 |
| 0.00 | −2.90 | −2.85 | −0.91 | −0.91 |
| +6.02 | −2.77 | −2.78 | **+2.93** | **+2.93** |

The revised valve trim factors in Heat and Beyond. In a separate 150-case 4× scan with Drive at maximum, the largest peak was −1.23 dBFS at full-scale input, Tone 100%, Heat 50% and Beyond 0%. The scan used three Tone values, five Heat values, five Beyond values and two input levels. A two-second logarithmic 20 Hz to 20 kHz pedal-only sweep at full scale, maximum Drive and maximum Tone peaked near 1.54 kHz at −1.46 dBFS at each rate.

The circuit has no output ceiling. A boosted input can take the pedal above full scale, as the last row shows. Later filters, wet gain, matching, input peaks and output trim also affect headroom. Leave room at the output when boosting. No solver resets occurred in these runs.

## Reproduction

Run from the project root using a C++20 compiler.

```sh
mkdir -p build-khan-response
clang++ -std=c++20 -O3 -Wall -Wextra -Wpedantic -ISource Tests/KhanResponse.cpp -o build-khan-response/verify
build-khan-response/verify
build-khan-response/verify --gain-scan
```

The 16× comparison run on Apple Clang 21 arm64 passed 100 checks with no failures. The optional scan passed 150 additional checks in a separate run. Local wall times across the four stereo input levels with valves and Beyond at maximum ranged from 106–127 ms per second at 4× and 189–221 ms at 8×. These timings cover the circuit and measurement loop only. DAW scheduling, block size, other processing and the UI affect real session performance.
