# Gain-ghis Khan pedal circuit

The reference for the diode stage is a solid-state overdrive. [Ibanez describes the TS808](https://www.ibanez.com/usa/products/detail/ts808_99.html) as a 9 V design built around a JRC4558D. Gain-ghis Khan combines a model of that principal signal path with a separate valve circuit. This is an independent design with no manufacturer affiliation or endorsement. All quantities below are SI, with voltage measured relative to the 4.5 V bias.

## What is connected

Component values and topology follow [Jack Orman's board trace, page 2](https://schematicheaven.net/effects/ibanez_ts9_tubescreamer.pdf#page=2). The drawing identifies the two output-network changes for the 808. The model ends at the level pot, before those parts.

1. A 27 nF input capacitor and 1 kΩ resistor feed 510 kΩ. An ideal unity buffer drives 1 µF into 10 kΩ. These two high-pass sections remove DC before clipping.
2. The non-inverting op amp has a 4.7 kΩ and 47 nF series leg to AC ground. Its feedback loop places the Drive resistor, 51 pF capacitor and two opposed 1N914 diodes in parallel. Drive sets the resistance to 51 kΩ + 500 kΩ × Drive. The series leg gives a 720.5 Hz corner for the additional gain. Bass remains in the unity path.
3. A 1 kΩ resistor feeds a 220 nF shunt and 10 kΩ bias resistor. The tone pot straddles the inputs of the second op amp. Its wiper feeds another 220 nF capacitor in series with 220 Ω. The second op amp has a 1 kΩ feedback resistor. Both capacitors interact in the same solve.
4. A 1 µF capacitor couples the output through 1 kΩ to a 100 kΩ level pot held fully up. The surrounding plugin sets gain and blend.

## Time stepping

Each channel has private capacitor histories. The calling pipeline supplies the oversampled rate F and smoothed controls. A trapezoidal capacitor has equivalent resistance r = 1/(2FC) and history h. Given capacitor voltage v and current i, v = h + r i and the next history is 2v − h. [Yeh, Abel and Smith, DAFx 2007](https://dafx.labri.fr/main/papers/p197.pdf) discuss implicit time integration of the nonlinear diode limiter and the limitations of sampling a stiff circuit.

For the gain stage let x be the non-inverting input, i the current into the 4.7 kΩ leg, d the voltage across the feedback path, R the drive resistance and G = 2F × 51 pF. The feedback equation is

    (G + 1/R) d + 2 Is sinh(d/U) = i + G h

The stage output is x + d. The [LTspice 1N914 model discussed by Analog Devices](https://ez.analog.com/design-tools-and-calculators/ltspice/f/q-a/117159/ltspice-diode-model-analysis) supplies Is = 2.52 nA and n = 1.752. U = n kT/q at 300 K. This approximation keeps the static current law and the explicit feedback capacitor. It omits series resistance, junction charge, recovery and temperature drift.

The odd current law allows solving only the positive half. In z = |d|/U the residual is strictly increasing and convex. The last diode tangent intersects the new load line at an upper bound. Large jumps use the tighter of a resistor-only bound and a one-way diode bound. Newton takes at most ten iterations. Close to zero, below 10⁻⁵ in the linear voltage estimate divided by U, the differential conductance at zero avoids cancellation. There are no tables, allocations, locks or unbounded loops in this stage.

For Tone t in [0,1] the pot fraction p = t²/(t² + (1−t)²) approximates a [20 kΩ W taper](https://pedalpartsandkits.com/w20k-alpha/). This choice is a smooth control law, without an individual pot measurement. The ideal op amp holds both inputs at the same voltage v. The two arms have equivalent resistance 20 kΩ × p(1−p) as seen from the wiper. With shunt and wiper histories hs and hw, g = 2F × 220 nF, and clipped input a, the equations are

    Gw = 1 / (220 + 1/g + 20000 p(1−p))
    v  = (a/1000 + g hs + (1−p) Gw hw) / (1/1000 + 1/10000 + g + (1−p) Gw)
    iw = Gw (v − hw)
    out = v + 1000 p iw

This includes the changing load on the first tone capacitor and the return current through the feedback arm. Both end stops are finite.

## Evidence and limits

Reproduce the standalone checks from the project root.

```sh
clang++ -std=c++20 -O3 -Wall -Wextra -Wpedantic -Werror -ISource Tests/KhanPedalTests.cpp -o /tmp/khan-pedal-validation
/tmp/khan-pedal-validation
```

On Apple Clang 21 arm64 all 49 checks passed. The worst complex relative error against independent small-signal impedances was 6.76 × 10⁻¹¹ over six frequencies from 40 Hz through 16 kHz, three tone settings and two sample rates. A separate time-domain implementation used stored branch currents, a two-variable tone matrix and 64 bisection steps per sample. For six rates from 32 to 1,536 kHz and changing controls, maximum output disagreement was below 7 × 10⁻¹² V. The test also covers DC rejection, reset, polarity, invalid samples and overload.

At 192 kHz, 1 kHz input and both controls centered, 50 mV peak produced approximately 284 mV peak and 400 mV peak produced 570 mV peak. The test loop took about 58–73 ns per mono sample in two local runs. That timing excludes oversampling, tubes, UI and other plugin processing.

These are numerical checks of the chosen equations. The op amps have ideal gain and bandwidth with approximate ±3 V headroom guards. Input overload is bounded before the coupling capacitors. The model omits detailed overload recovery, transistor impedances, bypass switching, noise, supply ripple, tolerances and the final output buffer. A physical comparison would require calibrated dry and wet measurements of a named pedal at known knob, source and load settings.
