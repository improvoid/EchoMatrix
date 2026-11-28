# Faust language notes for EchoMatrix

This is a focused Faust primer, not a replacement for the official manual. It
covers only the constructs used by `EchoMatrix.dsp`, with the semantics needed
to read the DSP and to reason about future changes.

Official references are collected in [`references.md`](references.md). The
most useful pages while working on this project are:

- Faust syntax: <https://faustdoc.grame.fr/manual/syntax/>
- UI labels and metadata: <https://faustdoc.grame.fr/manual/syntax/#user-interface-primitives-and-configuration>
- Compiler options: <https://faustdoc.grame.fr/manual/options/>
- `faust2juce`: <https://github.com/grame-cncm/faust/tree/master-dev/architecture/juce>

## 1. Program shape

A Faust program is a list of statements:

```faust
declare name "EchoMatrix";       // global metadata
declare author "ImprovOid";
import("stdfaust.lib");         // pulls in all standard libraries

numberOfDelays = 6;             // a constant definition

process = ...;                  // the signal processor entry point
```

- `declare` adds metadata; it is not DSP.
- `import("stdfaust.lib")` makes `si`, `os`, `de`, `ma`, etc. available.
- Definitions are compile-time substitutions. They are not variables in the
  imperative sense.
- `process` is the equivalent of `main`. It must exist.
- Comments are C++ style (`//` and `/* ... */`).

## 2. Faust is a block-diagram language

An expression is a block with inputs and outputs. The five composition
operators are the core of the language:

| Syntax | Name | Meaning |
| --- | --- | --- |
| `A , B` | parallel | Place `A` and `B` side by side. Inputs/outputs are concatenated. |
| `A : B` | sequential | Connect each output of `A` to the corresponding input of `B`. |
| `A <: B` | split | Duplicate each output of `A` to feed the inputs of `B`. The inputs of `B` must be a multiple of the outputs of `A`. |
| `A :> B` | merge | Sum the outputs of `A` into the inputs of `B`. The outputs of `A` must be a multiple of the inputs of `B`. |
| `A ~ B` | recursive | Feedback: each input of `B` is fed from the corresponding output of `A` through an implicit one-sample delay; each output of `B` is fed back to the corresponding input of `A`. Unconnected inputs of `A` become the inputs of the whole expression. |

Other essentials:

- `_` is the identity wire (one input, one output).
- `!` is the cut: it consumes a signal and produces nothing.
- `_,_` is two parallel wires (stereo passthrough).
- `(A, B) : C` groups expressions.
- `par(i, N, E)` duplicates `E` N times in parallel, with `i = 0..N-1`.
- `seq`, `sum`, and `prod` are the other iteration forms; EchoMatrix only uses
  `par`.

### Reading `A ~ B` precisely

For `A ~ B`:

1. The first `inputs(B)` outputs of `A` are connected to the inputs of `B`,
   with one sample of delay.
2. The outputs of `B` are connected to the first `inputs(B)` inputs of `A`.
3. The remaining inputs of `A` are the inputs of the composed expression.
4. All outputs of `A` remain available as outputs.

EchoMatrix uses this to feed the six delay outputs back into the first six
matrix rows, while the last two matrix rows remain the external stereo input.
The delay-line output is therefore delayed by one extra sample before it
re-enters the matrix.

## 3. Definition styles used in EchoMatrix

### Simple definition

```faust
fdMatrix(N) = Matrix(N, N);
```

### Function definition

```faust
modsaw(f, m) = (0.5 - m) : max(0.0) : _ * 2.0 * os.lf_saw(f);
```

`modsaw(f, m)` has two parameters. `f` is a frequency signal, `m` is the morph
control.

### Local definitions with `with`

```faust
modwave(j, f) = modsaw(f, m) + modsin(f, m) + modrevsaw(f, m) : si.smoo
with {
    m = hslider("...MW U%j...", 0.5, 0.0, 1.0, 0.001);
};
```

`with { ... }` is a local environment. The definitions inside can refer to the
function arguments.

### Partial application and infix notation

Faust allows both `min(x)` and `x : min`. In EchoMatrix:

```faust
: min(maxDelaySamples) : max(minDelaySamples)
```

means `min(signal, maxDelaySamples)` followed by
`max(signal, minDelaySamples)`. The omitted operand is the incoming signal.

Infix expressions such as `_ * 2.0 * os.lf_saw(f)` are shorthand for parallel
composition followed by multiplication.

## 4. UI primitives and label paths

EchoMatrix uses `hslider` for every control:

```faust
hslider("label", init, min, max, step)
```

The first argument is not only a display name. It is a **path specification**
that tells the compiler how to build the UI hierarchy.

### Group prefixes

| Prefix | Meaning |
| --- | --- |
| `t:` | tab group (`tgroup`) |
| `v:` | vertical group (`vgroup`) |
| `h:` | horizontal group (`hgroup`) |

A path can also be absolute (`t:Foo/...`) or relative (`../foo`). Groups are
separated by `/`.

### Ordering markers

`[1]`, `[2]`, ... at the start of a group or widget name set the order of
siblings. They are ordering metadata, not part of the displayed label. The
generated C++ UI callback labels do not contain them (but the static
`FAUST_*` macro paths do; see below).

### Variable parts of labels

`%` followed by a variable name substitutes the current value at compile time:

```faust
par(j, 6, hslider("MW U%j", ...))
```

produces `MW U0`, `MW U1`, ..., `MW U5`.

An optional width digit can be placed after `%`:

```faust
"Unit%2c Out"    // width 2 for the value of c
"U%1c to U%1in"  // width 1 for c and for in
```

For `c = 0`, `in = 3`, this becomes `Unit 0 Out` and `U0 to U3`. This is exactly
how the matrix labels in `EchoMatrix.dsp` are built.

The variable name can be braced to separate it from following text:

```faust
"Voice %{i}"
```

`%%` produces a literal `%`.

### How EchoMatrix uses the path syntax

The matrix slider:

```faust
volume(c, in) =
    hslider("t:EchoMatrix/h:[2]MatrixMixer/v:Unit%2c Out/U%1c to U%1in[style:knob]",
            0.0, 0.0, 1.0, 0.001)
    : si.smoo;
```

defines:

- tab `EchoMatrix`,
- group `MatrixMixer` (ordered second),
- vertical group `Unit c Out` (one group per source unit),
- slider `Uc to Uin`,
- knob style.

The delay slider:

```faust
hslider("t:EchoMatrix/v:[1]Delays/h:[2]Delay Time/DT U%j[unit:ms][scale:exp][style:knob]",
        0, 0, maxDelayMsec, 0.1)
```

defines the `Delays` page, the `Delay Time` group, and the `DT Uj` knobs.

> **JUCE-architecture quirk:** the two pages `Delays` and `MatrixMixer` are
> declared as `v:` and `h:` groups, not as `t:` groups. In the generated
> `JuceGUI`, any direct child box of a tab box is added as a tab, so they still
> appear as tabs. This works with this architecture but is not the most
> portable way to express tabs in Faust.

## 5. UI metadata

Metadata is written in square brackets after the label:

```faust
hslider("...DT U%j[unit:ms][scale:exp][style:knob]", ...)
```

The compiler removes it from the label and emits `UI::declare()` calls before
the widget is created.

| Metadata | Effect in this project |
| --- | --- |
| `[style:knob]` | The JUCE generic UI displays a rotary knob instead of a horizontal slider. |
| `[scale:exp]` | In stock Faust, an exponential UI mapping. **In this checked-in file, the converter was forced to linear and only the knob skew remains** (see `generated-juce-plugin.md`). |
| `[unit:ms]` | Adds ` ms` to the value text in the generic UI. |
| `[tooltip:...]` | Tooltip text. Not used by EchoMatrix. |
| `[hidden:0|1]` | Hide a control. Not used. |

Important: in Faust 2.32.16's JUCE architecture, `JuceParameterUI` does **not**
pass metadata to host parameters. The host-facing parameter for `DT U0` is a
plain linear `0..2000` float with no unit. The metadata only affects the
generic JUCE editor.

## 6. Library functions used by EchoMatrix

### `si.smoo`

`si.smoo` is shorthand for `si.smooth(0.999)`: a unity-DC-gain one-pole
low-pass used to de-zipper UI signals. The docs describe it as approximately a
7 Hz low-pass. The generated code implements it as:

```text
coefficient = 44.1 / SR          // ≈ 2π·7 / SR
y[n] = x[n] * coefficient + y[n-1] * (1 - coefficient)
```

In EchoMatrix it is applied to:

- every matrix gain,
- the delay-time slider,
- the modulation frequency,
- the modulation depth,
- the morphing LFO output,
- the output gain.

This is why parameter changes glide rather than jump. It also means the DSP
does not see a new value instantly.

Docs: <https://faustlibraries.grame.fr/libs/signals/#sismoo>

### `os.lf_saw`

A simple bipolar sawtooth in `[-1, 1]` at the given frequency. It is an LFO
waveform, not an anti-aliased audio oscillator.

Docs: <https://faustlibraries.grame.fr/libs/oscillators/#oslf_saw-ossaw1>

### `os.oscsin`

A sine oscillator at the given frequency, normally in `[-1, 1]`.

Docs: <https://faustlibraries.grame.fr/libs/oscillators/#ososcsin>

### `de.fdelay2`

A fractional delay line using second-order (three-point) Lagrange
interpolation, built on `de.fdelayltv`. Signature:

```faust
_ : de.fdelay2(maxDelaySamples, delayInSamples) : _
```

- `maxDelaySamples` is the buffer length (here `2 * ma.SR`).
- `delayInSamples` is a float; the fractional part is interpolated.
- The requested delay should be greater than `(N-1)/2`, i.e. greater than
  `0.5` samples for order 2. EchoMatrix clamps the delay to at least
  `ma.SR / 10000` samples (0.1 ms), which satisfies the constraint at typical
  audio sample rates.

The generated code reads three adjacent samples and computes a Lagrange
polynomial. Because the delay time is modulated, the delay line is read at a
moving fractional position; this produces the chorus/flange-like pitch
movement.

Docs: <https://faustlibraries.grame.fr/libs/delays/#defdelayn>

### `ma.SR`

The current sample rate, fixed at initialization. Faust supports 50 Hz to
192 kHz for this constant. EchoMatrix uses it to size the delay buffers and to
convert milliseconds to samples.

Docs: <https://faustlibraries.grame.fr/libs/maths/#masr>

## 7. Compiler and architecture notes

The checked-in C++ header says:

```text
Code generated with Faust 2.32.16
Compilation options:
  -a /usr/local/share/faust/juce/juce-plugin.cpp
  -lang cpp
  -es 1
  -single
  -ftz 0
```

| Option | Meaning |
| --- | --- |
| `-a .../juce-plugin.cpp` | Use the JUCE plugin architecture wrapper. |
| `-lang cpp` | Emit C++. |
| `-es 1` | Enable "extended semantics" in generated arithmetic (the default). |
| `-single` | Use single-precision `float` internally. |
| `-ftz 0` | Do not add flush-to-zero code to recursive signals. |

Useful diagnostics when a Faust compiler is available:

```bash
faust -json EchoMatrix.dsp          # machine-readable UI/DSP description
faust -svg EchoMatrix.dsp           # block diagrams in EchoMatrix-svg/
faust -lang cpp EchoMatrix.dsp      # plain C++ DSP, without JUCE
faust -cn EchoMatrixDSP EchoMatrix.dsp
```

The Faust IDE (<https://faustide.grame.fr/>) can do the same without a local
installation. Note that the repo uses Faust 2.32.16 (2021); current Faust is
2.8x. Regenerating with a newer compiler can change generated parameter IDs,
the generic UI, and even DSP details. Treat regeneration as a migration, not a
mechanical refresh.

## 8. Common Faust pitfalls relevant here

- **Spaces in labels become underscores in host parameter IDs.** The generated
  `PathBuilder::buildPath()` also adds a leading `/`.
- **Duplicate identical paths create one shared control.** EchoMatrix relies
  on this for the matrix labels; each `volume(c,in)` combination is unique.
- **Changing a group name changes the parameter path.** That breaks saved
  automation and presets, because the generated state stores paths as strings.
- **`hslider` values are control-rate signals.** The DSP smooths them where
  needed; do not assume sample-accurate changes.
- **The Faust `.dsp` is not the only source of truth while the project uses a
  patched generated file.** If you change the `.dsp`, you must either
  regenerate and re-apply the manual edits, or port the change into the
  generated file.
