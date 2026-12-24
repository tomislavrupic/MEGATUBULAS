# MEGATUBELAS · Gain-ghis Khan
## Pixel Records · MEGATUBULAS 0.4.0

This release extends MEGATUBULAS 0.3.0. It preserves the host name, bundle IDs, AU manufacturer and subtype, VST3 class identity, parameter IDs, schema and the original five factory program numbers.

### Find the sound

Open MEGATUBULAS and click **Gain-ghis Khan** above the character menu, or choose **Khan / Silk Road** from **Starting Points**. The first is a change of circuit with the shared settings preserved. The second loads a complete starting sound. **Return to Classic** switches the processor back. The two paths crossfade over 16 ms. The active path and settings save with the session.

| Try this | What you hear |
|---|---|
| Jade Boost | Low drive, brighter tone, a little dry signal. |
| Silk Road | Both 12AX7 stages, moderate heat, fully wet. |
| Horde | More interstage drive, some original bass and a second signal path emphasizing even harmonics. |
| Switch the valve pair off | Just the diode pedal in the wet path. Tone and Drive remain active. |
| Set Beyond to zero | Hear the two valve stages without the inverted parallel branch. |
| Hold the same riff and press Match | A two-second RMS measurement applies a held correction up to ±12 dB. Repeat after changing the sound. |

The large **Drive** knob changes feedback resistance. **Tone** changes the pedal network. **Heat** increases the signal sent to the first grid and the proportion of plate swing sent on to the second. Play loud, then immediately play soft. Coupling and cathode charge affect the next attack. V1 and V2 show peak plate current across channels with a decaying display. A grid lamp indicates more than 0.1 µA above the idle grid current after display smoothing. The glow is a visual meter, not a thermal simulation.

The four EQ bands, dry blend, output level, input trim, and optional pitch-following FM stay available. Lattice-specific selection, memory and coupling controls remain on the classic panel. Higher quality takes effect at the next host preparation. **4×** is economical, **8×** reduces foldback, and **16×** is the high-CPU option for demanding bounces. The additional mastering override preserves the original two-position quality automation. Confirm the pending message has gone away before rendering. Output has no limiter. Strong input trim, high EQ or positive Match gain can still cause peaks over 0 dBFS.

## Engineering notes

Signal flow runs through preconditioning, FIR upsampling, optional harmonic FM, the pedal circuit, optional buffered V1 and V2, FIR decimation, four-band EQ, wet gain, latency-aligned blend and output. The original character shelves approach unity for Khan. There is one independent instance of each nonlinear circuit per audio channel.

* [Pedal derivation and independent tests](KHAN_PEDAL.md) cover the diode feedback stage and interacting active tone capacitors. A full-scale input corresponds to 0.4 V peak before any preconditioning or FM. Pedal-only gain is 0.92 digital units per volt.
* [Triode reference calculations](TRIODE_REFERENCE.md) include [Dempwolf and Zölzer’s 12AX7 measurements and model](https://dafx.de/paper-archive/details/MGMeIyM6_9oAzOgKCuzEqw), independent DC, small-signal and transient solutions, and a cross-device comparison with [Philips data](https://www.r-type.org/pdfs/ecc83.pdf). [Blencowe’s common gain stage chapter](https://www.valvewizard.co.uk/Common_Gain_Stage.pdf) gives context on operating points, grid limiting and capacitor choice.
* [High-rate comparison and headroom](KHAN_RESPONSE.md) quantify the residual error at the output of the nonlinear chain. The reference is a finer simulation of this circuit. Bench measurements of a matching physical build and a listening test in a DAW are still outstanding.

V1 uses the RSD-1 fit, V2 the RSD-2 fit. Each has a 300 V supply, 100 kΩ plate resistor, 1.5 kΩ self-bias resistor, 1 MΩ grid return, 68 kΩ grid stopper, 22 nF input and output coupling capacitors, 470 kΩ output load, and the three published parasitic capacitances. The bypass capacitors are 1 µF and 4.7 µF respectively. The 300 V supply and buffered interstage attenuator are ideal. The tube specimens, their loading and the pedal together form a new hybrid. Supply dynamics, warm-up, noise, transformer hysteresis, valve ageing, stray wiring and amplifier cabinets are outside this model.

### Numerical method

In each stage a trapezoidal companion replaces each capacitor at the oversampled rate. At preparation we first solve the zero-input DC system with open capacitors, then precompute the inverse of the three-node linear conductance matrix. The capacitor histories start at the DC solution to avoid a power-up transient. Each sample eliminates linear nodes and solves for grid-to-cathode voltage and the effective cathode-law voltage with a two-variable Newton step. The Jacobian uses derivatives of the same cubic Hermite polynomials that interpolate the measured-fit current functions. Outside the table the analytical laws apply directly. The equations retain grid current and all three interelectrode capacitances inside the feedback solve. Convergence tolerance is 2 × 10⁻¹⁰ V on either residual, with at most 14 iterations. Nonfinite stage input or an unsuccessful solve restores idle bias and increments the test counter.

For normalized heat h, the buffered send is 1 + 2.45h² and the second-stage pad is 0.011 + 0.043h². An explicit gain compensation accounts for heat and the parallel path. These calibration choices affect level and drive. They are separate from the fitted tube parameters.

### Beyond

For a V2 input history x, two independent instances evaluate F(x) and F(−x). Adding them and dividing by two extracts the part of the response that is unchanged by polarity reversal. This includes even-order distortion and can include intermodulation on chords. A 34 Hz DC-removal filter acts on that branch. At normalized setting b the output before trim is (1 − 0.32b)F(x) + 2.2b × filtered even component. At zero the extra circuit is inactive. This lets one explore a deliberately exaggerated sound while preserving a repeatable reference setting.

## Validation

The local Apple Silicon Release build targets macOS 12+ with JUCE 8.0.14. All nine CTest suites pass, including the independent Python references, 338 processor integration checks and the high-rate comparisons. The allocation guard observed zero C++ heap allocations in guarded audio callbacks. The VST3 passed pluginval strictness 5. The Audio Unit was registered in a single test process, with eight programs and 29 parameters. It processed a stereo probe for each preset. No installed copy was changed. The distributed Mac AU, VST3 and standalone are Developer ID signed and Apple notarized. The tickets were stapled and verified after extracting the archive. Intel Macs are unsupported. The deployment target does not imply testing on every macOS version.

Older sessions without Khan parameters select Classic. Comparing restored 0.3 settings after JUCE parameter snapping produced identical samples. The untouched initial default and a touched, reselected default differed by at most 8.95 × 10⁻⁸ full scale due to percentage rounding. Loading older sessions with repeated entropy snapshots uses the newest one and future saves keep one copy.

Build using the root README and run CTest. The added independent checks are in Tests/KhanTriodeTests.cpp, Tests/KhanPedalTests.cpp, Tests/KhanResponse.cpp, Tests/triode_reference.py and Tests/triode_transient.py. The optional Apple-only AU probe is Tests/KhanLocalAU.cpp. The original MegaRender command remains the classic renderer.

## Listening comparison

[The 20-second film](https://tomislavrupic.github.io/MEGATUBULAS/assets/khan/MEGATUBELAS-Gain-ghis-Khan.mp4) uses one clean guitar take generated with Sound, plus the existing MEGATUBULAS dry bass recording. The same guitar passage plays through bypass, the diode section, both triodes and Beyond. The same opening bass phrase plays dry and with the valves before the controls sweep. All passages use the actual native processor at 48 kHz with the 16× option. Independent fixed level trims match each cut to −15 LUFS integrated, with short boundary fades. No other effect or backing track is added. The displayed meters and rolling trace are before the video trims. The opening and closing guitar is the high-drive setting. The final AAC export measured −15.2 LUFS with a −3.2 dBTP maximum.

The optional film renderer needs the full repository with the poster in Marketing/Khan and two local 48 kHz stereo recordings in output/film named guitar.wav and bass.wav. Supply at least 1.8 s of guitar and 7 s of bass, up to 10 s each. The source archive omits the original recordings. Run the built MicroPreview executable with --film and the absolute path to output/film, then run python3 scripts/finish-khan-film.py. It requires FFmpeg and about 4.2 GB for temporary native frames. The native controls and stage currents are captured at 30 frames per second. The decorative lettering and portraits use original project artwork. Generation prompts are in Artwork/Prompts/khan-*.txt.
