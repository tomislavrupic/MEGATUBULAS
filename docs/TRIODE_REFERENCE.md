# Gain-ghis Khan · 12AX7 references

Run `python3 Tests/triode_reference.py` from the project root. This offline Python standard library calculation uses the published equations directly. It shares no code with the audio processor. It checks its own fixed reference values and current balance. The figures below describe individual tube sections before any external scaling, pedal, mixing or resampling.

## What the model predicts

[Dempwolf and Zölzer, DAFx 2011](https://dafx.de/paper-archive/2011/Papers/76_e.pdf#page=4) fit their model to measured 12AX7 sections. We use equations 10–12 with the matching Table 1 parameters. RSD-1 and RSD-2 are two fits. EHX-1 provides a third comparison for the offline calculation.

For voltages relative to the cathode, the stable form in SI units is

```text
S(x,c) = max(x,0) + log1p(exp(-c |x|)) / c
Vgk    = Vg - Vk
Vak    = Va - Vk
Ik     = G  S(Vgk + Vak / μ, C)^γ
Ig     = Gg S(Vgk, Cg)^ξ + Ig0
Ia     = Ik - Ig
```

The fit gives a nonzero grid current even near idle. Its constant term affects the grid voltage through the 1 MΩ return. At 100 V plate to cathode and +0.5 V grid to cathode, the model predicts 248.99 µA of grid current for RSD-1 and 230.80 µA for RSD-2. This current loads the driving circuit and can redistribute charge on the coupling capacitor.

## DC operating points

The input and output capacitors are open at DC. The series 68 kΩ stopper carries no DC current. The grid sees a 1 MΩ return to ground. The reference solves the grid equation by bisection for each trial cathode voltage, then bisects the cathode equation. The plate has a 100 kΩ load to a 300 V supply and the cathode has a 1.5 kΩ resistor to ground.

```text
Vg = -1e6 Ig
Vk = 1500 Ik
Va = 300 - 100000 (Vk / 1500 - Ig)
```

| Fit | Va (V) | Vg (V) | Vk (V) | Ia (mA) | Ig (nA) |
|---|---:|---:|---:|---:|---:|
| RSD-1 | 204.353443 | −0.080250 | 1.434819 | 0.956466 | 80.250084 |
| RSD-2 | 201.620909 | −0.045270 | 1.475754 | 0.983791 | 45.270001 |
| EHX-1 | 201.235635 | −0.039170 | 1.481524 | 0.987644 | 39.170013 |

These are simulated node voltages relative to ground. Extra digits support software regression checks. They say nothing about physical measurement precision.

## Small-signal transfer

The reference linearizes the two currents analytically at each operating point. Five simultaneous complex nodal equations cover the junction between the input capacitor and stopper, grid, cathode, plate and output. Each capacitor contributes an admittance of j2πfC. The input network is 22 nF in series with 68 kΩ. The output uses 22 nF feeding 470 kΩ. The bypass capacitance is 1 µF for RSD-1 and 4.7 µF for RSD-2. The interelectrode capacitances follow the [paper, §5.6](https://dafx.de/paper-archive/2011/Papers/76_e.pdf#page=5) with 0.9 pF plate–cathode, 2.3 pF grid–cathode and 2.4 pF plate–grid. The latter couples the plate swing back to the grid, so no additional Miller capacitor is required.

| Frequency | RSD-1 gain (V/V) | Phase | RSD-2 gain (V/V) | Phase |
|---:|---:|---:|---:|---:|
| 82 Hz | 31.76605 | −148.19° | 50.06383 | −150.94° |
| 1 kHz | 57.61398 | −175.53° | 57.01302 | +179.16° |
| 8 kHz | 52.60324 | +154.29° | 51.36219 | +154.25° |
| 16 kHz | 41.50631 | +135.29° | 40.87056 | +135.77° |

These gains are magnitudes at the 470 kΩ load using the exp(+jωt) convention. The stage inverts. The script prints complex ratios too. The stronger bass response of the second stage reflects the larger cathode bypass capacitor as well as a different tube fit. For a trapezoidal discretization at processing rate Fs, compare a digital test frequency f with the continuous reference at (Fs/π) tan(πf/Fs). Use the internal sample rate when testing the oversampled circuit directly.

The script also prints the warped 192 kHz targets used by [the C++ section tests](../Tests/KhanTriodeTests.cpp). The comparison checks the small-signal complex response of each individual section without relying on a DAW.

## Nonlinear overload and recovery

[KhanTransient.cpp](../Tests/KhanTransient.cpp) records both C++ sections independently. [triode_transient.py](../Tests/triode_transient.py) drives the probes and solves all five circuit nodes directly. To run this check in isolation on a Mac with a C++20 compiler, use

```sh
clang++ -std=c++20 -O2 Tests/KhanTransient.cpp -o /tmp/KhanTransient
python3 -B Tests/triode_transient.py /tmp/KhanTransient
```

The source is a pair of differentiated Gaussian pulses. For x = (t − center) / σ the normalized waveform is −x exp((1 − x²) / 2), truncated at |x| = 10. A 5 V peak pulse centered at 3 ms with σ = 300 µs drives the grid into conduction. A 75 mV peak pulse centered at 10 ms with σ = 150 µs probes the partially recovered stage. Both stages begin at their DC operating point. Each run covers 125 ms at 192 kHz, including the initial sample.

The offline solver integrates the nodal current balance with the trapezoidal rule. It evaluates exact current laws, estimates their derivatives by centered voltage differences and solves a full five-by-five system at each Newton step. The plugin instead tracks capacitor histories and eliminates linear branches before iterating on two variables. Both use the same component values.

| Section | Peak grid current | Minimum Vak | Grid shift at 7 ms | Grid shift at 125 ms |
|---|---:|---:|---:|---:|
| RSD-1 | 35.44 µA | 95.84 V | −390.69 mV | −2.62 mV |
| RSD-2 | 39.75 µA | 92.47 V | −455.04 mV | −3.05 mV |

Across 24,001 samples per section the largest absolute C++ discrepancy at equal sample rates was 34.47 nV for grid, cathode, plate or output voltage, and 0.416 pA for grid or plate current. These values describe agreement between implementations of the same equations.

A second comparison reruns the first 12 ms of the reference at **768 kHz**, sampling the same continuous excitation. Comparing coincident times reveals the larger effect of the finite integration step. The maximum absolute output voltage differences were 25.26 mV for RSD-1 and 27.21 mV for RSD-2, respectively 0.02464% and 0.02634% of their reference peaks. Maximum grid and plate current differences reached 3.53 nA and 0.319 µA. The finer solution is another numerical estimate. This check covers the stated transient and the individual stages only.

## Independent hardware context

The [Philips ECC83 data sheet](https://www.r-type.org/pdfs/ecc83.pdf) lists typical values for another manufacturer. Its one-section amplifier table A(b) uses the same DC plate and grid resistors. Coupling and bypass capacitors do not influence this DC comparison. Each row uses the published cathode resistor for that supply voltage.

| Supply | Rk | Philips typical Ia | RSD-1 Ia | RSD-2 Ia |
|---:|---:|---:|---:|---:|
| 200 V | 1.8 kΩ | 0.65 mA | 0.583 mA | 0.603 mA |
| 250 V | 1.5 kΩ | 0.86 mA | 0.796 mA | 0.821 mA |
| 300 V | 1.2 kΩ | 1.11 mA | 1.065 mA | 1.093 mA |
| 350 V | 1 kΩ | 1.40 mA | 1.351 mA | 1.384 mA |
| 400 V | 820 Ω | 1.72 mA | 1.681 mA | 1.718 mA |

The negative feedback from cathode self-bias narrows the differences. With fixed electrode voltages the spread is larger. At Vak = 250 V and Vgk = −2 V, the Philips typical plate current is 1.2 mA. RSD-1 predicts 0.901 mA, RSD-2 predicts 1.020 mA and EHX-1 predicts 1.155 mA. At 100 V and −1 V the same comparison gives 0.5 mA typical against 0.274, 0.306 and 0.200 mA respectively. The [JJ ECC83S sheet](https://www.farnell.com/datasheets/2551888.pdf) also gives 1.2 mA for the first point and lists different nominal interelectrode capacitances.

These are cross-device comparisons. The paper's measured fits, data-sheet typical values and software tolerances serve different purposes. No matching physical stage was measured for this project.

## Limits

[Dempwolf's dissertation, §§6.7–6.10 and Appendix B](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2019/10/Dempwolf_Diss_Druckversion.pdf#page=95) discusses voltage-dependent smoothing and a more elaborate current split. Those variants require their own fits. The 2011 equations keep the grid current independent of plate voltage and the smoothing parameter constant. Their accuracy deteriorates at low plate voltage, particularly below about 20 V, and at high plate voltage with negative grid voltage. Subtracting a residual grid offset can even yield a tiny negative plate current at deep cutoff. The offline calculation retains the equations as published so that any protective behavior in a real-time implementation can be examined separately.
