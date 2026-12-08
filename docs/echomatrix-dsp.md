# EchoMatrix DSP — reverse-engineering notes

Source of truth: [`EchoMatrix.dsp`](../EchoMatrix.dsp) (108 lines).
Generated implementation: [`EchoMatrix/FaustPluginProcessor.cpp`](../EchoMatrix/FaustPluginProcessor.cpp)
(Faust 2.32.16, `mydsp` class starting around line 14258).

This document explains what the DSP does, not how the JUCE wrapper is built.
For the wrapper, see [`generated-juce-plugin.md`](generated-juce-plugin.md).

## 1. One-paragraph summary

EchoMatrix is a stereo effect built from six modulated fractional delay lines
and one 8 × 8 routing/feedback matrix. The matrix has eight inputs: the six
delay outputs plus the left and right audio inputs (`U0..U5`, `U6`, `U7`). It
has eight outputs: the six delay sends plus the left and right audio outputs.
Every matrix knob is a gain from one source unit to one destination unit, and
every knob is smoothed. The six delay sends go through `de.fdelay2`
(three-point Lagrange fractional delay) whose delay time is modulated by a
morphing saw/sine/reverse-saw LFO. The delay outputs are fed back into the
matrix through Faust's recursive composition, which adds one sample of delay.
The final stereo output crossfades between the dry input and the matrix's
`U6`/`U7` columns using an equal-power `Effect Mix` control, then applies a
master output gain. `Effect Mix` defaults to `1.0` (fully wet). All matrix
gains default to zero in the DSP, so the raw DSP is silent; the plugin's Init
patch applies a basic stereo delay.

## 2. Signal flow

```text
                         ┌──────────────────────────────────────────────┐
                         │                8 × 8 matrix G                │
 L_in ──────────────────►│ row 6                                        │
 R_in ──────────────────►│ row 7                                        │
                         │                                              │
 delay0 out ────────────►│ row 0 ──► column 0 ──► fdelay2 ──► delay0 out │
 delay1 out ────────────►│ row 1 ──► column 1 ──► fdelay2 ──► delay1 out │
 delay2 out ────────────►│ row 2 ──► column 2 ──► fdelay2 ──► delay2 out │
 delay3 out ────────────►│ row 3 ──► column 3 ──► fdelay2 ──► delay3 out │
 delay4 out ────────────►│ row 4 ──► column 4 ──► fdelay2 ──► delay4 out │
 delay5 out ────────────►│ row 5 ──► column 5 ──► fdelay2 ──► delay5 out │
                         │                                              │
                         │ column 6 ──► × output gain ──► L_out         │
                         │ column 7 ──► × output gain ──► R_out         │
                         └──────────────────────────────────────────────┘
        ▲                                                              │
        └──────────── feedback, one sample of delay ◄──────────────────┘
```

The output block also mixes the dry input through the equal-power `Effect Mix`
crossfade before the master output gain; see section 5.

The feedback arrows are the `~` operator. The matrix does **not** read the
delay output that was computed in the current sample; it reads the previous
sample's delay output. The generated code confirms this: the matrix sums use
`fRec0[1]..fRec5[1]` (the previous values), not `fRec0[0]..fRec5[0]`.

## 3. Matrix mathematics

Let:

- `g[i][j]` be the knob `Ui to Uj` (`i, j = 0..7`), after smoothing;
- `x[i]` be the input to matrix row `i`;
- `y[j]` be the output of matrix column `j`.

Then, for every sample:

```text
x[0..5] = previous delay outputs z0..z5
x[6]    = L_in
x[7]    = R_in

y[j] = Σ(i = 0..7) g[i][j] * x[i]          for j = 0..7

send[j] = y[j]                              for j = 0..5
z[j]    = fdelay2(2 * SR, D[j]) applied to send[j]

m = effectMix
wg = sin(m * pi / 2)
dg = cos(m * pi / 2)

L_out = outputGain * (wg * y[6] + dg * L_in)
R_out = outputGain * (wg * y[7] + dg * R_in)
```

Equivalently, with `x` as a row vector and `G[i][j]` as a source-to-destination
matrix, `y = x · G`.

### Direction convention: source → destination

The UI label is literal: `U0 to U6` means **source U0** (delay 0 output) goes
**to destination U6** (left output). The matrix groups are named by the source:

| Group | Contains | Meaning |
| --- | --- | --- |
| `Unit 0 Out` | `U0 to U0` ... `U0 to U7` | Everything fed by delay 0's output |
| `Unit 1 Out` | `U1 to U0` ... `U1 to U7` | Everything fed by delay 1's output |
| ... | ... | ... |
| `Unit 5 Out` | `U5 to U0` ... `U5 to U7` | Everything fed by delay 5's output |
| `Unit 6 Out` | `U6 to U0` ... `U6 to U7` | Everything fed by the left input |
| `Unit 7 Out` | `U7 to U0` ... `U7 to U7` | Everything fed by the right input |

The README on the website describes the same thing with "rows" and "columns":
its "column" is the source group, and its "row" is the destination within that
group. In the `.dsp`, the first index is always the source and the second is
always the destination.

### Why the recursion matters

`matrixDelays(N)` is:

```faust
matrixDelays(N) =
    _,_ :
    ( fdMatrix(N + 2) : par(i,N, effects(i)),_,_ )
    ~ par(r,N,_)
    : par(l,N,!),_,_
```

- `fdMatrix(N+2)` is the 8 × 8 matrix.
- `par(i,N,effects(i)),_,_` applies the six delays to the first six matrix
  outputs and passes the last two matrix outputs through.
- `~ par(r,N,_)` feeds the six delay outputs back into the first six matrix
  inputs, with a one-sample delay.
- `par(l,N,!),_,_` discards the six delayed outputs and keeps only the last
  two (the matrix's left/right output columns).

If you bypass or reimplement the recursion, you must preserve the one-sample
delay; otherwise the feedback loop becomes an algebraic loop.

## 4. Delay lines and modulation

### Delay time

```faust
dtime(j) =
    hslider("...DT U%j[unit:ms][scale:exp][style:knob]", 0, 0, maxDelayMsec, 0.1)
    : si.smoo
    : *(1.0 + modOsc(j)) * ma.SR / 1000.0
    : min(maxDelaySamples)
    : max(minDelaySamples);
```

In words, for delay `j`:

```text
base_ms   = smoothed(DT_j)                  // 0..2000 ms
mod       = smoothed(modWave_j) * smoothed(MD_j)
samples   = base_ms * (1 + mod) * SR / 1000
D_j       = clamp(samples, 0.0001 * SR, 2 * SR)
```

- `DT_j` is the delay-time knob in milliseconds (0..2000).
- `MD_j` is the modulation depth (0..0.8).
- `modWave_j` is the morphing LFO output, nominally in `[-1, 1]`.
- With `MD = 0.8`, the delay time can swing from 20% to 180% of the base time.
- The minimum delay is `0.0001 * SR` samples (0.1 ms), not zero. At 44.1 kHz
  that is 4.41 samples; at 192 kHz it is 19.2 samples.
- The maximum delay is `2 * SR` samples (2 seconds).
- Because the base time itself is smoothed, turning the `DT` knob glides the
  delay time rather than jumping.

**If `DT_j` is 0, modulation depth has no effect**: the base time is zero, and
`0 * (1 + mod)` is still zero, so the clamp holds the delay at 0.1 ms.

### The morphing LFO

```faust
modsaw(f,m)    = (0.5 - m) : max(0.0) : _ * 2.0 * os.lf_saw(f);
modsin(f,m)    = (((m < 0.5) * m * 2.0) + ((m >= 0.5) * (1.0 - m) * 2.0)) * os.oscsin(f);
modrevsaw(f,m) = (m - 0.5) : max(0.0) : _ * 2.0 * (0.0 - os.lf_saw(f));
modwave(j,f)   = modsaw(f,m) + modsin(f,m) + modrevsaw(f,m) : si.smoo
with {
    m = hslider("...MW U%j...", 0.5, 0.0, 1.0, 0.001);
};
```

The morph knob `m` crossfades three waveforms:

| `MW` value | Dominant waveform | Coefficient |
| --- | --- | --- |
| `0.0` | sawtooth | 1 |
| `0.5` | sine | 1 |
| `1.0` | reverse sawtooth | 1 |

The formulas produce a linear crossfade:

```text
sawCoeff = 2 * max(0.5 - m, 0)
sinCoeff = 2 * (m < 0.5 ? m : 1 - m)
revCoeff = 2 * max(m - 0.5, 0)

modWave = smoo(sawCoeff * lf_saw(f) + sinCoeff * oscsin(f) - revCoeff * lf_saw(f))
```

At intermediate values two waveforms are mixed; the sum is not normalized to
unit amplitude, which is intentional (the morph is a timbre control).

`MF_j` sets the LFO frequency (0..10 Hz). `MF` is smoothed, and the LFO output
is smoothed again by `si.smoo`; the modulation is therefore gentle and never
discontinuous at the control level. The README notes that full saw and full
reverse saw can still produce clicks because the delay time changes abruptly
at the waveform wrap.

### Fractional delay

`de.fdelay2` is a second-order (three-point) Lagrange interpolating delay. It
reads three adjacent samples at a fractional position. The order-2
interpolation is valid for delays greater than 0.5 samples; the 0.1 ms minimum
is comfortably above that at typical audio sample rates. The generated code
reads indices `i`, `i+1`, and `i+2` around the requested delay and applies the
Lagrange coefficients.

Modulating the delay time changes the read position continuously, which
produces the pitch/chorus movement. Large, fast modulation produces audible
pitch shifting; small, slow modulation produces chorus/width.

## 5. The output stage

```faust
stereoSplit = _,_ : matrixDelays(numberOfDelays) : _,_;

effectXfade = (_,_) <: (stereoSplit : *(xgain),*(xgain)), (_*ygain), (_*ygain) :> _,_
with {
    effectMix = hslider("...Effect Mix", 1.0, 0.0, 1.0, 0.001) : si.smoo;
    gain = effectMix * (ma.PI / 2.0);
    xgain = sin(gain);
    ygain = cos(gain);
};

process = _,_ : effectXfade : (_*outputGain),(_*outputGain)
with {
    outputGain = hslider("...Output Gain", 0.9, 0.0, 2.0, 0.01) : si.smoo;
};
```

- `Effect Mix` is an equal-power dry/wet crossfade. At `0.0` the output is
  fully dry, at `1.0` it is fully wet, and at `0.5` both paths are at about
  `0.707`.
- `Effect Mix` defaults to `1.0`, so existing patches and presets keep their
  fully wet behavior.
- `outputGain` is a **master** gain applied after the crossfade, so it scales
  both the wet and dry paths.
- It does not reduce feedback inside the matrix. Lowering the output gain can
  hide a runaway feedback loop, but it will not stop it internally.
- The default is 0.9; the range is 0..2.0, so the output can be boosted.

## 6. Complete control map

There are 90 host parameters (`FAUST_ACTIVES 90`): 1 effect mix, 1 output
gain, 24 delay controls, and 64 matrix gains. The machine-readable version is
[`parameters.csv`](parameters.csv).

CSV columns:

| Column | Meaning |
| --- | --- |
| `parameter_id` | Host parameter ID (`PathBuilder` format, leading `/`, spaces as `_`). |
| `label` | Short Faust label, e.g. `DT U0`. |
| `group` | Enclosing group path. |
| `kind` | `output_gain`, `delay_time`, `mod_freq`, `mod_depth`, `mod_wave`, or `matrix_gain`. |
| `source_unit`, `destination_unit` | Matrix indices for `matrix_gain` rows; blank otherwise. |
| `default`, `min`, `max`, `step` | DSP values. |
| `unit` | Faust UI unit (`ms` for delay time; blank otherwise). |
| `scale` | Faust UI scale metadata (`exp` for DT/MF/MD; blank otherwise). |
| `dsp_variable` | Generated `mydsp` field, e.g. `fHslider8`. Useful when reading the generated C++. |

Remember: `unit` and `scale` are **UI metadata only**. The host parameter is
linear and unitless in this Faust version (see
[`generated-juce-plugin.md`](generated-juce-plugin.md#parameter-ranges-are-linear)).

### Delays page

| Control | Label pattern | Range | Default | Step | UI metadata | Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| Effect Mix | `Effect Mix` | 0.0 .. 1.0 | 1.0 | 0.001 | — | Equal-power dry/wet crossfade |
| Output Gain | `Output Gain` | 0.0 .. 2.0 | 0.9 | 0.01 | — | Post-crossfade master stereo gain |
| Delay Time | `DT U0` .. `DT U5` | 0 .. 2000 ms | 0 | 0.1 | `unit:ms`, `scale:exp`, `style:knob` | Base delay time |
| Mod Frequency | `MF U0` .. `MF U5` | 0 .. 10 Hz | 0.05 | 0.001 | `scale:exp`, `style:knob` | LFO frequency |
| Mod Depth | `MD U0` .. `MD U5` | 0 .. 0.8 | 0 | 0.001 | `scale:exp`, `style:knob` | Delay modulation amount |
| Mod Wave | `MW U0` .. `MW U5` | 0 .. 1 | 0.5 | 0.001 | `style:knob` | Saw → sine → reverse saw morph |

Notes:

- `DT` is displayed with `ms` in the generic UI.
- `[scale:exp]` is **not** a true exponential value mapping in this checked-in
  file: the generated `uiConverter` was changed to always use
  `LinearValueConverter`, and the knobs only receive a skew factor
  (`kExp → 0.5`, `kLog → 1.5`). The host parameter is linear.
- All four delay controls are per-delay and are independent.
- `MF` defaults to 0.05 Hz, which is very slow. `MD` defaults to 0, so the
  default LFO is inaudible until depth is raised.

### Matrix page

Each of the 64 matrix knobs has:

| Property | Value |
| --- | --- |
| Label | `Ui to Uj` |
| Range | 0.0 .. 1.0 |
| Default | 0.0 |
| Step | 0.001 |
| UI | `style:knob` |
| Meaning | Gain from source unit `i` to destination unit `j` |

Grouping:

| Group label | Sliders |
| --- | --- |
| `Unit 0 Out` | `U0 to U0` ... `U0 to U7` |
| `Unit 1 Out` | `U1 to U0` ... `U1 to U7` |
| `Unit 2 Out` | `U2 to U0` ... `U2 to U7` |
| `Unit 3 Out` | `U3 to U0` ... `U3 to U7` |
| `Unit 4 Out` | `U4 to U0` ... `U4 to U7` |
| `Unit 5 Out` | `U5 to U0` ... `U5 to U7` |
| `Unit 6 Out` | `U6 to U0` ... `U6 to U7` |
| `Unit 7 Out` | `U7 to U0` ... `U7 to U7` |

Host parameter IDs (generated `PathBuilder` format):

```text
/EchoMatrix/MatrixMixer/Unit_0_Out/U0_to_U0
...
/EchoMatrix/MatrixMixer/Unit_7_Out/U7_to_U7
```

### Useful routing examples

These are the examples from the project website, expressed in the DSP's
source → destination convention:

| Patch | Matrix settings |
| --- | --- |
| Simple stereo delay | `U6→U0 = 1`, `U7→U1 = 1`, `U0→U0 = .5`, `U1→U1 = .5`, `U0→U6 = .75`, `U1→U7 = .75`, `U6→U6 = .75`, `U7→U7 = .75` |
| Ping-pong | Same as above, but replace the self-feedback with `U0→U1 = .5` and `U1→U0 = .5` |
| Chorus/flange into delay | `U6→U0 = 1`, `U7→U1 = 1`, `U0→U0 = .5`, `U1→U1 = .5`, `U0→U2 = 1`, `U1→U3 = 1`, `U2→U2 = .5`, `U3→U3 = .5`, `U0→U6 = .75`, `U1→U7 = .75`, `U2→U6 = .75`, `U3→U7 = .75`, `U6→U6 = .75`, `U7→U7 = .75`; set `DT U0/U1 ≈ 25 ms`, `DT U2/U3 ≈ 250 ms`, `MF U0/U1 ≈ .4/.5`, `MD U0/U1 ≈ .2` |
| Left input to both outputs (dry) | `U6→U6 = 1`, optionally `U6→U7` for a split |
| Right input to both outputs (dry) | `U7→U7 = 1`, optionally `U7→U6` |
| Delay 0 to left output only | `U0→U6 = 1` (and route an input to `U0`) |
| Feedback on delay 0 | `U0→U0 > 0` |
| Cross-feedback between delays 0 and 1 | `U0→U1 > 0` and `U1→U0 > 0` |

## 7. DSP defaults and the Init patch

At DSP initialization:

- all 64 matrix gains = 0,
- output gain = 0.9,
- all delay times = 0 ms (clamped to 0.1 ms internally),
- all mod depths = 0,
- all mod frequencies = 0.05 Hz,
- all mod waves = 0.5 (sine).

The raw DSP is therefore silent: no input reaches a delay, and no delay or
input reaches an output. The plugin's **Init** preset immediately applies a
basic stereo delay on top of those defaults:

- `DT U0 = 250 ms`, `DT U1 = 300 ms`,
- feedback `U0→U0 = 0.35`, `U1→U1 = 0.30`,
- inputs `U6→U0 = 0.65`, `U7→U1 = 0.70`,
- outputs `U0→U6 = 0.55`, `U1→U7 = 0.55`,
- dry paths `U6→U6 = 0.45`, `U7→U7 = 0.45`,
- output gain `0.95`, `Effect Mix = 1.0` (fully wet).

The processor applies this patch during construction when no host state has
been restored. The custom editor is not required, so hosts that load the plugin
without opening its GUI still get the Init sound.

To build a patch from the raw DSP defaults, at minimum:

1. Route an input to a delay, e.g. `U6→U0 = 1`.
2. Route that delay to an output, e.g. `U0→U6 = 1`.
3. (Optional) Route the dry input to the output, e.g. `U6→U6 = 1`.
4. Set `DT U0` to a nonzero time.
5. (Optional) Raise `MD U0` and set `MF U0`/`MW U0` for modulation.

For a conventional stereo delay, use the table in section 6. The website
README also has flow diagrams in `Images/`.

## 8. Stability, memory, CPU, latency

### Feedback stability

There is no normalization, limiter, or damping in the feedback path. The
matrix is a full 8 × 8 mixer, so a loop can have gain greater than 1 even if
every individual knob is below 1 (for example, several sources summing into
one delay input). The output gain is after the matrix and does not protect the
loop.

Practical guidance:

- Keep the sum of gains feeding a delay input at or below 1.
- Keep feedback paths (`Ui→Ui` and cross-feedback) modest.
- Very short delay times with high feedback can run away quickly.
- There is no DC blocker in the loop; a DC offset can accumulate.
- If a patch screams, lower the matrix gains or the delay time, not just the
  output gain.

### Memory

The generated `mydsp` allocates six delay buffers:

```text
fVec0, fVec2, fVec3, fVec4, fVec5, fVec6  [524288 floats each]
```

That is `6 × 524288 × 4` bytes = **12,582,912 bytes ≈ 12.0 MiB** (about
12.6 MB decimal). The sine table adds `65536 × 4 = 262,144` bytes (256 KiB).
Small state arrays add a few kilobytes.

Why 524288? `fdelay2` needs a power-of-two ring buffer large enough for the
maximum delay at the maximum supported sample rate:

```text
2 seconds × 192000 Hz = 384000 samples
next power of two    = 524288
```

At 44.1 kHz the same buffers support 2 seconds because the delay is expressed
in samples (`2 × SR`). At 192 kHz they are still just large enough.

There are also 90 one-pole smoothing states and a handful of oscillator phase
states; these are negligible compared with the delay buffers.

### CPU

Per sample, the DSP performs approximately:

- 64 matrix multiply-adds for the eight outputs,
- 64 one-pole smoothing updates for the matrix gains,
- 6 fractional delay reads (3 taps each),
- 6 LFOs, each with a saw/sine computation and a one-pole smoother,
- 6 delay-time conversions and clamps,
- a few crossfade and output gain operations.

This is modest for a modern CPU, but the six 524288-sample buffers are the
dominant memory cost. The effect is not vectorized (`-single`, `-es 1`, no
`-vec` in the compile options).

### Latency and tail

- The plugin reports zero latency (`setLatencySamples` is not used).
- `getTailLengthSeconds()` returns `0.0` in the generated wrapper. With a
  2-second delay and feedback, the real tail can be much longer. Hosts may cut
  the tail when bouncing or freezing.
- A future version should declare a tail in Faust, e.g.
  `declare tail_sec "12";` (supported by newer `faust2juce`), or override
  `getTailLengthSeconds()` in the generated wrapper.
- The output stage has an equal-power dry/wet crossfade (`Effect Mix`). The
  matrix's direct input-to-output paths (`U6→U6`, `U7→U7`, etc.) can still be
  used for parallel dry routing inside the delay network.

## 9. Parameter count and scaling the design

With `N = numberOfDelays`, the matrix is `(N+2) × (N+2)` and the control count
is:

```text
1 effect mix + 1 output gain + 4N delay controls + (N+2)² matrix gains
```

| N | Matrix | Total controls |
| --- | --- | --- |
| 6 (current) | 8 × 8 | 90 |
| 7 | 9 × 9 | 110 |
| 8 | 10 × 10 | 133 |

Changing `numberOfDelays` also changes:

- the number of delay buffers and memory use,
- the matrix UI groups (one per source),
- every matrix parameter path and the total parameter count,
- the feedback structure (`par` counts),
- the generated code size.

Changing any label or group name changes the host parameter IDs and the state
keys. That breaks saved sessions, automation, and presets. If parameter IDs
must change, plan a migration.

## 10. Known limitations / future DSP work

These come from the DSP itself, independent of the GUI:

- No feedback damping/filtering; high frequencies can accumulate.
- No saturation or limiter; overload is possible.
- No DC blocker.
- No tempo sync inside the DSP; tempo sync is a wrapper feature.
- The only dry/wet control is the global post-matrix `Effect Mix` crossfade.
- No per-delay bypass or level control (matrix gains can be used).
- Full saw/reverse-saw modulation can click at the waveform wrap.
- No macro controls.
- Tail length not reported to the host.
- All matrix gains are smoothed at a fixed ~7 Hz; this is fine for control
  changes but limits very fast modulation of the matrix itself.
- The modulation waveform is mono per delay; there is no per-delay stereo
  phase offset.
- The six delays all run at the same sample rate and share one write index.

Possible extensions (not implemented):

- Add a one-pole low-pass or DC blocker in each feedback path.
- Add a soft clip/limiter before the output.
- Add a tempo-synced delay-time mode (BPM → ms).
- Add a wet/dry or matrix direct-path macro.
- Add per-delay pan or width by routing through the matrix.
- Add more delay units (`numberOfDelays`) and a larger matrix.
- Replace `fdelay2` with a different interpolator for a different character.
- Add filters or other effects inside `effects(j)`.
