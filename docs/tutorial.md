# EchoMatrix tutorial

This guide teaches EchoMatrix from a standing start: install it, understand the
screen, build a basic stereo delay, then move on to modulation, tempo sync,
presets, morphing, templates, the randomizer, and your own patches.

It describes EchoMatrix 2.00 as it behaves today. For DSP internals and build
details, see the other documents in this folder.

---

## 1. What EchoMatrix is

EchoMatrix is a stereo delay and feedback-network effect inspired by the Yamaha
UD Stomp used by Allan Holdsworth. It has:

- **six delay lines** (`U0`–`U5`), each with its own time, modulation frequency,
  modulation depth, and modulation waveform,
- **two stereo ports**: `L` (`U6`, left in/out) and `R` (`U7`, right in/out),
- an **8 × 8 matrix** that connects the six delay outputs, the L/R inputs, and
  the L/R outputs in any combination, including feedback,
- a global **Effect Mix** dry/wet crossfade and a master **Output Gain**.

There are no filters, saturation, or reverb. The character comes from delay
times, modulation, and the way the matrix feeds the delays into each other.

---

## 2. Install and open

### Windows

1. Run `EchoMatrixSetup.exe` (from the GitHub Releases/Install folder or the
   project page). It needs administrator approval because it writes to the
   shared VST3 folder.
2. It installs `echomatrix.vst3` to
   `%CommonProgramFiles%\VST3\ImprovOid`.
3. Rescan VST3 plugins in your host and insert **ImprovOid → EchoMatrix**.

The installer is unsigned, so SmartScreen may ask you to choose **More info →
Run anyway**.

To build it yourself, see the repository README; `scripts/build.ps1` produces a
VST3 and a standalone executable.

### macOS

1. Download `EchoMatrixMacOS2.pkg` from the project page and open it. It needs
   administrator approval and installs the VST3 to
   `/Library/Audio/Plug-Ins/VST3` and the AU to
   `/Library/Audio/Plug-Ins/Components`.
2. Alternatively, unzip `EchoMatrixMacOS2.zip` and copy the two bundles into
   `~/Library/Audio/Plug-Ins/VST3/` and `~/Library/Audio/Plug-Ins/Components/`.
3. Rescan plugins in your host and insert **ImprovOid → EchoMatrix**.

The macOS builds are universal (Intel and Apple Silicon) and unsigned, so
allow them under **System Settings → Privacy & Security** if macOS asks.

### First open

The editor is 1180 × 760 px by default and can be resized from 1000 × 680 to
1600 × 1100. On first open with no restored session, the **Init** patch is
already loaded: a basic 250/300 ms stereo delay, so you should hear something
immediately when audio is playing.

If you hear nothing, skip to **Troubleshooting** at the end.

---

## 3. The window at a glance

![EchoMatrix editor with the delay cloud and inspector](../Images/EchoMatrix_Tutorial_Main.png)

*U0 selected: the preset bar and toolbars across the top, the delay cloud on
the left, and the inspector on the right with the delay controls, Morph toggle,
Effect Mix, and Output Gain.*

- **Top bar** – preset filter, preset list, Save, Delete, Init, Show all, Reset
  View, status messages. The preset combo is the only name display; renaming
  happens in the Save dialog.
- **Second row** – Templates, Random, Copy, Paste, Add Tap, Undo, and the
  **Times / Route / Mod** locks used by the randomizer.
- **Cloud tab** – the 2.5D view of the six delays and the two stereo ports.
- **Matrix tab** – the same 8 × 8 routing matrix as 64 rotary controls.
- **Inspector** – edits whatever you selected in the cloud/grid, plus the Morph
  panel and the global Effect Mix / Output Gain.

### The inspector

Select a delay node and the inspector shows:

| Control | Meaning | Range |
| --- | --- | --- |
| **Delay Time** (`DT`) | Base delay length | 0.1–2000 ms |
| **Mod Freq** (`MF`) | LFO speed | 0–10 Hz |
| **Mod Depth** (`MD`) | How far the delay time is modulated | 0–0.8 |
| **Mod Wave** (`MW`) | LFO shape: 0 = saw, 0.5 = sine, 1 = reverse saw | 0–1 |
| **Sync** + division | Tempo-lock this delay | see §7 |
| **Reset** | Return this delay to a clean state | — |

Select a connection (or a self-feedback ring) and the inspector shows its
**Gain** (0–1). Select nothing and it shows the help text. The **Highlight
Inputs / Outputs** toggles colour incoming and outgoing links for the selected
node, which is useful when a patch gets busy.

At the bottom of the inspector, always visible:

- **Effect Mix** – equal-power dry/wet crossfade. `0` = dry only, `1` = wet only
  (the default), `0.5` = equal blend. Matrix paths `L→L` / `R→R` are a second
  way to keep a dry signal, independent of this control.
- **Output Gain** – master level after the mix, 0–2.0 (default 0.9).

---

## 4. The matrix in plain language

The matrix is the heart of EchoMatrix. Every cell answers one question:

> **How much of unit *i* (the source) goes into unit *j* (the destination)?**

- **Columns** are sources. **Rows** are destinations.
- Rows/columns `0`–`5` are delays `U0`–`U5`.
- Row/column `6` is the **left** channel, `7` is the **right** channel.
- `U6 to U0` (matrix cell source 6, destination 0) sends the left input into
  delay 0.
- `U0 to U6` sends delay 0 into the left output.
- `U0 to U0` is feedback: delay 0 feeding itself.
- `U6 to U6` sends left input straight to left output (a dry path).

The DSP equation, if you like formulas:

```text
x = [ delay0_out, delay1_out, delay2_out, delay3_out,
      delay4_out, delay5_out, L_in, R_in ]

y[j] = sum over i of  matrix[i][j] * x[i]

out_L = Output Gain * y[6]
out_R = Output Gain * y[7]
```

Feedback has one extra sample of delay (the Faust `~` operator), so the matrix
reads the previous sample's delay outputs.

### Reading a patch

Take the Init patch:

```text
L in ──0.65──► U0 ──0.55──► L out
 │               │ 0.35 (feedback)
 └───0.45──────────────────► L out
R in ──0.70──► U1 ──0.55──► R out
 │               │ 0.30 (feedback)
 └───0.45──────────────────► R out
```

Two independent delays with feedback and a dry path. Everything else is silent.

### Keeping feedback under control

Because all matrix gains are non-negative, the feedback loop's loudness is
bounded by the sum of the gains feeding each delay input:

- For each of the six delay destinations, keep the sum of the six
  delay→delay gains (`U0→U0` … `U5→U5`) at or below **0.85**.
- For every destination, keep the whole column sum (including L/R inputs) at or
  below **1.0**.

There is no limiter or DC blocker. If a patch starts to run away, lower the
`Ui→Ui` gains first. The right-click menu on a matrix cell has **Normalise
Matrix**, which rescales the feedback columns automatically.

---

## 5. Build your first patch

### Step 1 – start clean

Click **Init** in the top bar. You now have the 250/300 ms stereo delay.

### Step 2 – choose delay times

In the Cloud tab, click `U0` and set **Delay Time** to `375 ms`. Select `U1`
and set `420 ms`. The node size follows the delay time.

You can also drag a delay node vertically in the cloud: up = longer, down =
shorter (about 2 ms per pixel). The inspector knob follows.

### Step 3 – hear the difference between the two sides

Pan the delays by routing them to different outputs:

- Matrix cell `U0 to L` = `0.7`
- Matrix cell `U1 to R` = `0.7`

The easiest way is the Matrix tab: click-and-drag the rotary for that cell, or
type a value into the small text box under it. Double-clicking a cell resets it
to `0`. Right-clicking a cell opens row and column tools.

### Step 4 – remove the dry signal if you want a fully wet effect

Turn **Effect Mix** to `1.0` (it is already there by default) and lower
`L to L` / `R to R` to `0`. Now only the delayed sound reaches the output.

### Step 5 – save it

Click **Save**. A dialog asks for a **name** and a **category**. Pick `Delay`,
name it `My First Delay`, and click **Save** (or press Enter). **Cancel** or
Escape aborts without writing anything.

The preset appears in the top-bar list in name order and is marked with a
trailing `*` because it is a user preset. It is stored as XML in

```text
%APPDATA%\EchoMatrix\Presets\Delay\My_First_Delay.echomatrix.xml
```

---

## 6. Modulation

Each delay has its own LFO. Start with `U0` selected:

1. **Mod Freq** = `0.35 Hz`
2. **Mod Depth** = `0.08`
3. **Mod Wave** = `0.5` (sine)

You should hear a gentle chorus-like movement. Things to try:

| Goal | Settings |
| --- | --- |
| Chorus / widening | Time 15–30 ms, Freq 0.3–1.5 Hz, Depth 0.15–0.3, Wave 0.5 |
| Slow drift | Time 200–600 ms, Freq 0.05–0.2 Hz, Depth 0.01–0.05 |
| Tape-ish wobble | Freq 0.4–1 Hz, Depth 0.02–0.05, Wave 0.2–0.35 |
| Seasick | Freq 1–3 Hz, Depth 0.3–0.6, Wave 0 or 1 |

The waveform control morphs continuously:

- `0.0` – saw (rising)
- `0.25` – saw/sine blend
- `0.5` – sine
- `0.75` – sine/reverse-saw blend
- `1.0` – reverse saw

Full saw and reverse saw shapes can click at the waveform wrap. Keep depth
small if you use them on audible material.

The modulation amount is a **fraction of the delay time**, so a 20 ms delay with
depth `0.3` moves within roughly ±6 ms, while a 500 ms delay with the same depth
moves within ±150 ms.

---

## 7. Tempo sync

Sync is per delay. With a delay selected:

1. Tick **Sync**.
2. Choose a division: `1/32`, `1/16T`, `1/16`, `1/8T`, `1/16D`, `1/8`, `1/4T`,
   `1/8D`, `1/4`, `1/2T`, `1/4D`, `1/2`, `1/2D`, `1 bar (4/4)`.
3. The delay time knob becomes read-only and the computed time and host BPM are
   shown underneath.

Details:

- The division list is ordered; the default is **1/4**.
- `1 bar` assumes 4/4.
- If the host provides no tempo, EchoMatrix uses **120 BPM** and labels it
  “(default)”.
- Sync updates on a 25 Hz timer, so changes glide rather than jump. It keeps
  working with the editor closed.
- While a delay is synced, host automation of its raw delay-time parameter is
  overridden by the sync time.
- Times are clamped to 0.1–2000 ms; very slow or fast tempos show “(clamped)”.

---

## 8. Presets

### Factory presets

125 presets, 25 each in **Delay**, **Chorus**, **Rhythmic**, **SpecialFX**, and
**All Six**. They are embedded in the plugin. Every one is strict stereo and
validated for stability.

- Use the **Category** box to filter, or leave it on **All**.
- The list is grouped by category and sorted by name; user presets are merged
  into the same order and marked `Name *`.
- **Init** is always the first entry and loads the basic stereo delay.

### Loading

Pick a preset from the list. Loading resets the DSP to its defaults, applies the
preset's stored values, restores its sync states, and refreshes the cloud,
grid, and inspector. One undo step is recorded.

### Saving

**Save** opens the Save Preset dialog:

- **Name** – prefilled from the current preset (or `User Preset`).
- **Category** – Delay, Chorus, Rhythmic, SpecialFX, or All Six.
- **Save** writes the file; **Cancel**, Escape, or the window close button
  aborts.

Saving writes all 90 parameters plus the six sync states. Re-saving with the
same name and category overwrites that file; choose a new name to keep both.

User presets live under:

```text
%APPDATA%\EchoMatrix\Presets\<Category>\*.echomatrix.xml
```

Older files placed directly in `Presets\` still load and show as
`Uncategorised`.

### Deleting

Select a user preset and click **Delete**. Factory presets cannot be deleted
(there is no confirmation dialog, so be sure).

### Morphing two presets

The **Morph** toggle at the top right of the inspector turns the inspector into
a preset blender:

1. Tick **Morph**. The panel appears with **Preset A**, **Preset B**, and an
   **A→B** slider at 0 % (100 % A).
2. Choose **Preset A**. That preset loads normally, so you hear it.
3. **Preset B** becomes available. Choosing it does not change the sound yet.
4. With both set, the slider enables.
5. Move the slider from 0 % (A) to 100 % (B). All 90 parameters blend
   continuously; the matrix topology and timbre morph with it.
6. Choosing a different A or B re-applies the blend at the current position.
7. Untick **Morph** to hide the panel. **The blended values stay live.**
8. Press **Save** to store the result as an ordinary user preset.

Notes:

- Preset A and B use the same merged, starred catalog as the top bar.
- Both sync settings cannot be blended; they switch from A to B at 50 %. The
  smoother hides most of the change.
- The morph slider is an editor control, not a host parameter. It cannot be
  automated, and reopening the session restores the blended values with the
  panel closed.
- Morphing pushes one undo step per slider drag. Ctrl+Z restores the patch from
  before the drag and closes the Morph panel.
- The Save dialog is prefilled with `<A> x <B>` after you move the slider, so
  the morph does not silently overwrite A.

### Session state

Host save/reload stores all parameters, sync states, and the preset name. The
selected preset name is restored when the editor reopens.

---

## 9. Templates

Templates are structural starting points, separate from presets. Click
**Templates**:

- **Replace Patch** – discard the current patch and apply the template.
- **Keep Times** – keep current delay times, replace routing/modulation.
- **Keep Modulation** – keep current LFO settings, replace times/routing.
- **Merge Routing** – add the template's active matrix connections on top of
  the current patch, then normalise.

The menu also has **Save Current as Template…** (stored in
`%APPDATA%\EchoMatrix\Templates\*.echomatrix-template.xml`) and **Open
Templates Folder**.

Apply modes record an undo step. Loading a template exits Morph mode first.

---

## 10. Randomizer

Click **Random**. The menu offers:

| Item | Effect |
| --- | --- |
| **New Random Patch** | Generate a complete stable patch |
| **Variation of Current** | Randomize around the current patch |
| **Randomize Routing** | Only change the matrix |
| **Randomize Times** | Only change delay times |
| **Randomize Modulation** | Only change LFO settings |
| **Repeat Last Random** | Regenerate the last seed |
| **New Random Preset (save)** | Generate, then open the Save dialog |

The **Times / Route / Mod** locks at the right end of the toolbar keep that
section unchanged. They apply to **New Random Patch** and **Variation of
Current**; asking to randomize a section that is locked shows “That section is
locked” and does nothing. For example, lock **Route** and press New Random
Patch to audition new times and modulation through the same matrix.

Random patches are constrained: they are audible (input → delay → output),
strict stereo, and keep feedback sums inside the stable range. They also store
their seed, so **Repeat Last Random** can reproduce a happy accident.

---

## 11. Patch tools and shortcuts

| Tool | What it does |
| --- | --- |
| **Copy** | Copy the selected delay and its incoming/outgoing routing |
| **Paste** | Paste it into the selected delay |
| **Add Tap** | Duplicate the selected delay into the next free unit with time × 1.5 (or the next note division if the delay is synced) |
| **Undo** | Step back through up to 32 patch snapshots |

Right-click in the cloud:

- **Node** – copy/paste settings or settings+routing, duplicate, add tap,
  reset.
- **Edge** – clear, set gain to 0.5 or 1.0, select source/destination node.
- **Background** – paste into first free unit, undo, reset view, clear all
  routing.

Right-click a matrix cell for **Copy/Paste Row**, **Copy/Paste Column**,
**Clear Row/Column**, **Clear Entire Matrix**, and **Normalise Matrix**.

Keyboard:

| Shortcut | Action |
| --- | --- |
| `Ctrl+Z` | Undo |
| `Ctrl+C` | Copy selected delay + routing |
| `Ctrl+V` | Paste delay + routing into selected delay |

Cloud gestures:

- **Drag empty space** – orbit
- **Mouse wheel** – zoom
- **Click empty space without dragging** – deselect
- **Click a node** – select it
- **Double-click a node** – focus the camera on it
- **Drag a delay node vertically** – change its delay time (up = longer)
- **Click an edge or feedback ring** – select that gain
- **Drag an edge vertically** – change its gain (up = louder)

The **Show all** toggle shows all 64 matrix links, with zero-gain links dashed.
**Reset View** restores the camera.

---

## 12. Recipes

### A. Wide ping-pong delay

Start from **Init**, then set:

| Control | Value |
| --- | --- |
| `DT U0` / `DT U1` | 375 ms / 375 ms |
| `U6 to U0` | 0.65 |
| `U1 to U0` | 0.35 |
| `U7 to U1` | 0.65 |
| `U0 to U1` | 0.35 |
| `U0 to L` | 0.60 |
| `U1 to R` | 0.60 |
| `L to L` | 0.40 |
| `R to R` | 0.40 |

Feedback bounces left → right. Column sums stay at 1.0 and the feedback
columns at 0.35. Slight detuning of one time (e.g. 383 ms) widens it further.

### B. Chorus into a longer delay

Use `U0`/`U1` as modulated short delays feeding `U2`/`U3`:

| Control | Value |
| --- | --- |
| `DT U0` / `DT U1` | 18 ms / 22 ms |
| `MF U0` / `MF U1` | 0.6 Hz / 0.55 Hz |
| `MD U0` / `MD U1` | 0.25 / 0.25 |
| `DT U2` / `DT U3` | 280 ms / 320 ms |
| `L to U0`, `R to U1` | 0.55 |
| `U0 to U0`, `U1 to U1` | 0.30 |
| `U0 to U2`, `U1 to U3` | 0.45 |
| `U2 to U2`, `U3 to U3` | 0.35 |
| `U0 to L`, `U2 to L` | 0.30 / 0.30 |
| `U1 to R`, `U3 to R` | 0.30 / 0.30 |
| `L to L`, `R to R` | 0.35 |

The chorus is heard on its own and through the delays. Effect Mix at 1.0;
lower it for more dry signal.

### C. Rhythmic dotted-eighth delay

1. Load **Init**.
2. Select `U0`, tick **Sync**, choose **1/8D**.
3. Select `U1`, tick **Sync**, choose **1/4** (or `1/8D` again for a
   same-division stereo echo).
4. Route `L to U0`, `R to U1`, `U0 to L`, `U1 to R`, and modest feedback
   `U0 to U0` / `U1 to U1` (0.25–0.4).
5. Follow the host tempo and save it as a **Rhythmic** preset.

### D. Six-tap cloud

Use all six delays as taps of one gesture:

- Times: 90, 130, 175, 230, 300, 390 ms
- Each delay: `MD` 0.01–0.03, `MF` 0.1–0.5 Hz
- Input: `L to U0` 0.25, `L to U2` 0.25, `L to U4` 0.25;
  `R to U1` 0.25, `R to U3` 0.25, `R to U5` 0.25
- Outputs: alternate `U0/U2/U4 → L` 0.22 and `U1/U3/U5 → R` 0.22
- Feedback: `U0→U0` … `U5→U5` around 0.25–0.3

Column sums stay under 1.0. Load a factory **All Six** preset first if you want
a reference structure.

---

## 13. Troubleshooting

| Symptom | Check |
| --- | --- |
| **No sound at all** | Effect Mix at 1 means wet only; confirm `L→L`/`R→R` or delay→output routing; click **Init**; check the host input. |
| **Only one speaker** | Look at both output columns (`… to L` and `… to R`). The factory presets are stereo; hand-made patches often forget one side. |
| **Very quiet** | Raise Output Gain (max 2.0) or matrix gains; check Effect Mix. There is no limiter. |
| **Feedback keeps growing** | Lower `Ui→Ui` gains; use **Normalise Matrix**; keep feedback column sums ≤ 0.85. |
| **Echo tail is cut off** | The plugin reports zero tail length, so some hosts truncate long feedback. Bounce/print if needed. |
| **Synced time will not change** | A synced delay ignores its delay-time control and host automation. Untick Sync to take manual control. |
| **Sync looks stuck** | The host may not report tempo; the fallback is 120 BPM. |
| **A user preset is missing** | Check the category folder under `%APPDATA%\EchoMatrix\Presets`; use **All** to see every category. |
| **Save overwrote a preset** | User saves with the same name+category replace the file. Rename in the Save dialog before saving. |
| **Morph panel is gone after reload** | By design: the blended values persist, but the panel and A/B choice are not stored. |
| **No sound after randomizing** | Check the locks; press Undo, or load Init and rebuild. |

---

## 14. Reference

### Parameter ranges

| Parameter | Range | Default | Notes |
| --- | --- | --- | --- |
| Delay Time `DT` | 0.1–2000 ms | 0 ms | 0 ms is inaudible; sync overrides |
| Mod Freq `MF` | 0–10 Hz | 0.05 Hz | |
| Mod Depth `MD` | 0–0.8 | 0 | Fraction of delay time |
| Mod Wave `MW` | 0–1 | 0.5 | saw ↔ sine ↔ reverse saw |
| Matrix gain | 0–1 | 0 | Source → destination |
| Effect Mix | 0–1 | 1.0 | 0 dry, 1 wet, equal power |
| Output Gain | 0–2.0 | 0.9 | After the mix |

90 host parameters in total: 1 Effect Mix, 1 Output Gain, 24 delay controls,
64 matrix gains.

### File locations

| Data | Path |
| --- | --- |
| User presets | `%APPDATA%\EchoMatrix\Presets\<Category>\*.echomatrix.xml` |
| User templates | `%APPDATA%\EchoMatrix\Templates\*.echomatrix-template.xml` |
| Windows VST3 install | `%CommonProgramFiles%\VST3\ImprovOid\echomatrix.vst3` |
| macOS VST3 install | `/Library/Audio/Plug-Ins/VST3/echomatrix.vst3` (pkg) or `~/Library/Audio/Plug-Ins/VST3/echomatrix.vst3` (zip) |
| macOS AU install | `/Library/Audio/Plug-Ins/Components/echomatrix.component` (pkg) or `~/Library/Audio/Plug-Ins/Components/echomatrix.component` (zip) |

### MIDI, automation, and state

- All 90 parameters are exposed to the host and can be automated and restored
  with the session. Synced delay times override automation of `DT`.
- The Morph slider is editor-only and cannot be automated.
- EchoMatrix does not use MIDI. It is a stereo-in/stereo-out effect.

### Limitations to keep in mind

- No filters, saturation, limiter, DC blocker, or per-delay level; use matrix
  gains for balance.
- No per-delay bypass; route its output to zero instead.
- Extreme saw modulation can click at the waveform wrap.
- The host may cut long feedback tails because the plugin reports no tail.
- The macOS 2.0 packages (`EchoMatrixMacOS2.pkg`, `.zip`, `.dmg`) are unsigned
  and not notarized, so the first load may need a Privacy & Security override.
