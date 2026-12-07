# 3D delay-cloud GUI concept

**Status:** implemented as v1 in
[`EchoMatrix/EchoMatrixCustomEditor.h`](../EchoMatrix/EchoMatrixCustomEditor.h).
See [`implementation-notes.md`](implementation-notes.md) for what shipped, the
build fixes, and the pluginval results. This document remains the design
rationale and the baseline for future changes.

This document turns the idea of a rotatable 3D delay cloud into a concrete
specification that can be built on top of the existing EchoMatrix DSP.

The core idea:

- show the six delay units and the stereo input/output as nodes in a 3D cloud,
- show the 64 matrix gains as connections between nodes,
- encode delay time as node size, connection gain as connection thickness,
- rotate/zoom the cloud to inspect it,
- click a delay node to edit its delay parameters,
- click a connection to edit that matrix gain,
- use colour and line style to communicate signal reachability and zero gains.

## Locked baseline

The design decisions are now fixed for the first implementation. The full
decision log is in [section 12](#12-decision-log).

| Area | Choice |
| --- | --- |
| Renderer | 2.5D software renderer with `juce::Graphics`; no OpenGL in v1. |
| Reachability | Path-based (not direct-edge-only), using `ε = 0.0005`. |
| Zero edges | Dashed; all 64 links shown by default, with a toggle to hide zero links. |
| Layout | Fixed node positions in v1. |
| Node size | Log/sqrt delay-time mapping with a minimum radius and numeric label. |
| Ports | `U6`/`U7` are distinct fixed-size port nodes, not delay spheres. |
| Editing | 3D selection + docked inspector; 2D matrix grid is the precision/accessibility fallback. |
| Selection | Persists while orbiting; a click without drag on empty space deselects. |
| Link visibility | "Show all" is on by default (all 64 links); selected link yellow. |
| Input/output highlight | Independent **Inputs** (mint) and **Outputs** (orange) toggles for the selected delay. |
| Stereo labels | U6/U7 are displayed as `L`/`R` everywhere in the custom UI. |
| Presets | DSP values only; camera and layout live in application settings. |

## 1. Why this maps well to EchoMatrix

The DSP is already a graph:

- **8 nodes**: `U0..U5` (delays), `U6` (left), `U7` (right).
- **64 directed edges**: every `Ui → Uj` matrix gain, including self-loops.
- **4 parameters per delay**: delay time, mod frequency, mod depth, mod wave.
- **1 global parameter**: output gain.
- **1 gain per edge**: the matrix knob.

That is small enough to render and hit-test comfortably, even without a full
3D engine. The challenge is not performance; it is visual clarity. A complete
8 × 8 directed graph contains 64 edges, and many of them can be visible at
once.

## 2. Scene layout

A fixed layout is chosen for the first version. A force-directed layout
would move while the user edits gains and would make the cloud hard to learn.

Suggested layout:

```text
                         U6 (Left)
                           /  |
                         /    |
        U0 ─── U1 ─── U2     |        <- delays in a ring/hexagon
          \   /  \   /       |
            U5 ─── U4 ─── U3
                           |
                         U7 (Right)
```

More precisely:

- Place `U6` (left) and `U7` (right) at the two poles of a vertical axis.
- Place `U0..U5` on a hexagon around the equator, in order.
- This gives a natural "cloud" with a clear stereo axis.
- Delays are labelled `U0`..`U5`; the poles are `L (U6)` and `R (U7)`.
- Render `U6`/`U7` as distinct **port nodes** (for example rounded rectangles
  or rings) with a fixed size. Only the six delay nodes use radius to encode
  delay time, so the stereo ports are not mistaken for delays.
- Self-loops (`U0→U0`, etc.) are drawn as arcs around the node.
- Opposite directions (`Ui→Uj` and `Uj→Ui`) are drawn as two offset curves so
  they do not overlap.

Alternatives to consider later:

- a cube with 8 vertices (more 3D, less intuitive),
- a ring of all 8 nodes (simpler, but loses the input/output distinction),
- user-draggable node positions (useful for advanced users, but adds state and
  layout-persistence questions).

Chosen: fixed layout for v1, with saved camera presets rather than saved node
positions.

## 3. Visual encodings

| DSP property | Visual encoding | Notes |
| --- | --- | --- |
| Delay time `DT` | Node radius | Use a perceptual scale (log/sqrt), with a minimum radius so a 0 ms delay is still visible. Show the exact value in the inspector and on hover. |
| Mod depth `MD` | Halo thickness or pulse amplitude | A pulsing halo makes modulation visible without changing the node's click target. |
| Mod frequency `MF` | Pulse rate | Slow = barely moving; fast = visibly pulsing. Optionally animate only when selected. |
| Mod wave `MW` | Halo shape / icon | Saw, sine, reverse saw. A small waveform icon in the inspector is clearer than trying to draw the exact waveform in 3D. |
| Matrix gain `Ui→Uj` | Connection thickness | Map 0..1 to a minimum/maximum stroke width. Use thickness plus opacity for readability. |
| Zero gain | Thin dashed connection | Dashed = the parameter is exactly zero. At low opacity in the overview; full opacity when the node/edge is selected. |
| Signal direction | One larger arrowhead at the destination end | Every non-self link, including zero-gain dashed links, shows its destination arrow. Opposite directions are separate curves, each with one destination arrow. |
| Self-feedback | Ring/arc around the node | Thickness encodes `Ui→Ui`. Click the ring to edit. No arrowhead: the ring reads as the feedback path on its own. |
| Input/output reachability | Node fill/outline colour | See section 4. |
| Selected node/edge | Glow + outline | Always draw the selection on top, even if it is behind other geometry. |
| Selected delay inputs | Mint-green link highlight | Optional **Inputs** toggle highlights links whose destination is the selected delay. |
| Selected delay outputs | Orange link highlight | Optional **Outputs** toggle highlights links whose source is the selected delay. |
| Hover | Highlight node and all its edges | Dim everything else. This is the main tool for reducing clutter. |

### Node size details

Delay time spans 0..2000 ms, and the useful range is often 10..500 ms. A linear
radius mapping makes short delays tiny. Use something like:

```text
t = clamp(log1p(DT_ms / 20) / log1p(2000 / 20), 0, 1)
radius = radius_min + t * (radius_max - radius_min)
```

- `radius_min` keeps a 0 ms (internally 0.1 ms) delay visible and clickable.
- `radius_max` should not dominate the scene.
- Perspective scaling multiplies the radius slightly; keep the factor small so
  the delay-time encoding remains legible.
- Show the numeric delay time on hover and in the inspector.

### Connection thickness details

Gain is 0..1. A useful mapping is:

```text
if gain <= 0:
    dashed, 1 px, low opacity
else:
    width = width_min + gain * (width_max - width_min)
    opacity = 0.25 + 0.75 * gain
```

- `width_min` ~1.5 px, `width_max` ~10 px (scale with DPI).
- Zero edges are dashed and visually quieter than any nonzero edge.
- Selected edge gets a bright outline/glow in addition to its thickness.
- Avoid encoding gain by hue alone; thickness + opacity is more robust.

## 4. Reachability and node colour

The user's idea: delays with no connection amplitude to the input or output
should look different. Two definitions were considered; **path reachability is
the chosen one**.

### Option A — direct connections only (not chosen)

- Input-connected if `G[6][j] > ε` or `G[7][j] > ε`.
- Output-connected if `G[j][6] > ε` or `G[j][7] > ε`.

Simple, but misses the case where a delay is fed through another delay.

### Option B — path reachability (chosen)

Build a directed graph using only edges with gain above a small threshold
`ε = 0.0005` (half the UI step).

- **Input-reachable**: there is a directed path from `U6` or `U7` to the node.
- **Output-reachable**: there is a directed path from the node to `U6` or `U7`.
- A node can be:
  - **active**: input-reachable and output-reachable,
  - **input-only**: reachable from input, but cannot reach output,
  - **output-only**: can reach output, but not reachable from input,
  - **isolated**: neither.

Use `ε` to avoid treating numerical dust as a connection. Compute this from the
parameter values (target values), not the smoothed internal DSP values, so the
colour does not flicker while a gain is ramping.

Suggested colours (dark theme):

| Status | Colour | Badge/icon |
| --- | --- | --- |
| Active (in + out) | cyan/teal | solid ring |
| Input-only | blue | inward arrow |
| Output-only | amber | outward arrow |
| Isolated | desaturated grey | dashed ring |

Do not rely on colour alone: add a badge, outline style, or tooltip text. This
also helps colour-blind users.

At the default patch all matrix gains are zero, so all nodes are unconnected:
the six delays are **isolated** and the L/R port nodes have no edges. As soon
as the user connects an input and an output path, the relevant nodes light up.
That is a useful visual explanation of why the default patch is silent.

## 5. Interaction model

### Camera

- **Left-drag on empty space**: orbit (yaw/pitch).
- **Mouse wheel / pinch**: zoom.
- **Middle/right-drag**: pan (optional).
- **Double-click a node**: focus/fly-to that node.
- **Background drag**: orbit without clearing the current node/edge selection.
- **Background click without drag**: deselect and return to overview.
- **Home / reset button**: return to the default view.
- Optional **auto-rotate** when idle; off by default to avoid motion sickness.

Constrain pitch (for example ±80°) to avoid gimbal confusion. Animate camera
changes with a short ease so the user keeps spatial orientation.

"Get closer to a specific delay" can be implemented as:

1. animate the camera target toward the node,
2. reduce the camera distance,
3. fade the rest of the cloud to low opacity,
4. show the node inspector.

A back button or `Esc` returns to the overview.

### Node interaction

- **Hover**: highlight the node and all incoming/outgoing edges; show a tooltip
  with delay time, modulation, and reachability status.
- **Click**: select the node; open the inspector. The inspector's **Inputs**
  and **Outputs** checkboxes control whether incoming (mint) and outgoing
  (orange) links are highlighted for the selected delay.
- Node `U6`/`U7` are displayed as `L`/`R` in the cloud, tooltips, inspector,
  and matrix headers.
- **Double-click**: focus camera (optional; single click can also ease the
  camera).
- **Drag**: dragging a delay node vertically changes its delay time (up
  increases, down decreases); the background still orbits the camera.

### Connection interaction

- **Hover**: highlight the edge; show `Ui→Uj` and the current gain.
- **Click**: select the edge; open its gain in the inspector.
- **Click-hold and drag vertically**: change the gain directly. Up increases,
  down decreases; the range is clamped to 0..1. A simple click without
  movement only selects.
- **Right-click**: reset to 0, copy/paste, solo (future).
- **Self-loop ring**: click to select; drag up/down to change feedback.

Because edges can overlap, provide a way to disambiguate:

- repeated clicks cycle through nearby edges,
- a small hover list of candidates,
- or an inspector list of all edges for the selected node (chosen).

### Inspector

A docked side panel (collapsible on small screens) is chosen for v1.

For a selected delay node:

- `DT`, `MF`, `MD`, `MW` knobs,
- numeric delay time,
- effective modulation range,
- LFO waveform preview,
- reachability status,
- outgoing gains `Uj→...` and incoming gains `...→Uj`,
- reset/all-zero buttons.

For a selected edge:

- `Ui → Uj` label,
- gain slider + numeric entry,
- reset to 0,
- optionally a "solo" that dims all other edges.

The inspector is also the accessible, keyboard-friendly fallback for the 3D
view.

## 6. Reducing the 64-edge hairball

This is the most important design problem. A fully connected 8-node graph with
all 64 edges visible is dense. Chosen strategy:

### Overview mode

- Show all nonzero edges at full or medium opacity.
- Show zero edges as thin dashed lines at very low opacity (or hide them).
- Label only the nodes; show edge labels on hover.

### Selected-node mode

- Show all edges incident to the selected node at full opacity.
- Dim all other edges to ~10%.
- Show zero edges of the selected node as dashed so the user can see what is
  available to connect.
- Highlight the node's source group (`Unit i Out`) or destination group.

### Focus mode

- Bring the selected node toward the camera.
- Fan its outgoing edges into a readable arc; optionally list them in the
  inspector.
- Dim or hide unrelated nodes.
- `Esc`/back returns to overview.

### Zero-edge visibility

The user wants dashed zero connections. Options:

1. Always show all 64 dashed edges at low opacity. Communicates the full
   matrix; **chosen as the default**.
2. Show zero edges only for the selected node/edge. This is what happens when
   **Show all** is turned off.
3. A toggle "show all zero connections" for users who want the full map.

**Chosen behavior:** all 64 links are shown by default. Zero-gain links are
dashed, 1 px, and low opacity, but still show their destination arrow.
**Show all** is checked at startup; turning it off hides zero links except for
the selected node's links. The selected node's links are highlighted light blue
and the selected link is yellow in either mode.

### 2D matrix fallback

Even with a good 3D view, precise editing of 64 gains is easier in a grid.
Consider a second view/tab:

- an 8 × 8 matrix grid with row/column headers,
- same colour coding,
- click/drag to edit,
- synchronized selection with the 3D view.

The 3D cloud is for understanding and navigation; the grid is for precise
editing. This hybrid is likely the best product experience, and it also
provides accessibility and a fallback if 3D is disorienting.

## 7. Rendering options in JUCE

### Option 1 — 2.5D software renderer (chosen for v1)

Project 3D points to 2D in `Component::paint()` and draw with `juce::Graphics`,
`juce::Path`, gradients, and shadows.

Pros:

- no extra dependencies,
- works with JUCE 6.0.8 and the current editor architecture,
- easy text labels and tooltips,
- trivial performance for 8 nodes and 64 edges,
- full control over dashed lines, arrowheads, and accessibility overlays.

Cons:

- no true depth buffer; edges/nodes must be sorted back-to-front (painter's
  algorithm),
- no real 3D lighting; use fake shading/glow,
- intersections/occlusion are approximate.

For this scene size, the cons are acceptable. A simple perspective projection
is enough:

```text
rotate point by yaw/pitch
translate by camera distance
project: x' = focal * x / z, y' = focal * y / z
scale to viewport
```

Draw order:

1. edges sorted by average depth (farthest first),
2. nodes sorted by depth,
3. selection/hover overlay last.

### Option 2 — OpenGL renderer

Use `juce::OpenGLContext` + `juce::OpenGLRenderer` from the `juce_opengl`
module.

Pros:

- true depth buffer and occlusion,
- smooth glow/bloom,
- more convincing 3D.

Cons:

- shader/VAO/VBO code,
- text rendering is harder (use a 2D overlay with projected label positions),
- driver/context issues,
- more testing and maintenance,
- overkill for 8 nodes.

**Chosen:** start with 2.5D. Move to OpenGL only if visual quality or edge
occlusion becomes a real problem after the 2.5D version is usable.

### Option 3 — External 3D engine

Not recommended. Adding a 3D engine or web view to a VST3 editor increases
binary size, platform risk, and integration complexity for little gain at this
scale.

## 8. Architecture sketch

Keep the DSP and parameter model separate from the renderer.

```text
ParameterModel
  - 89 parameter IDs, labels, ranges, values
  - get/set by ID
  - change notifications

GraphModel
  - 8 nodes (U0..U7)
  - 64 edges (source, destination, gain)
  - reachability status

SceneModel
  - fixed node positions
  - camera (yaw, pitch, distance, target)
  - projection and hit-testing
  - selection/hover state

CloudView : juce::Component
  - paint()
  - mouseDown/Drag/Up/Wheel
  - timer for camera easing and modulation animation
  - reads ParameterModel; does not write DSP directly in paint

Inspector : juce::Component
  - node/edge parameter editing
  - keyboard-accessible fallback

PresetManager
  - reads/writes ParameterModel values
  - does not store camera state in the preset
```

Parameter edits from the cloud should go through the same path as the rest of
the custom GUI (prefer `AudioProcessorParameter::setValueNotifyingHost`, or
write the zone and call `GUI::updateAllGuis()`). Never edit Faust zones from
the audio thread, and never do file I/O in `paint()`.

## 9. Real-time / animation notes

- 8 nodes and 64 edges are cheap to draw; a 60 Hz timer is fine during
  interaction and animation.
- Repaint only when the camera moves, a parameter changes, or an animation is
  active; avoid a permanent 60 Hz repaint when idle.
- Optional signal-flow pulses can be driven by gain values rather than actual
  audio. Actual per-edge audio levels would require instrumenting the DSP and
  are not necessary for v1.
- Delay-time modulation can be shown as a pulsing halo. The UI does not know
  the DSP's internal LFO phase; approximate it with the same formulas and a
  UI timer, or omit the animation and show a static waveform icon.
- Camera easing should be time-based, not frame-based, for consistent speed.

## 10. Accessibility and fallbacks

A 3D-only UI is hard for keyboard users, screen readers, and users who find
motion disorienting.

Provide:

- a 2D matrix grid / list view with the same parameters,
- keyboard navigation: Tab through nodes, Shift+Tab through edges, arrows to
  adjust the selected value, Enter to edit, Esc to go back,
- text labels and tooltips for every node and edge,
- a "reduce motion" option that disables auto-rotation and camera animation,
- colour-blind-safe status badges (not colour alone),
- a visible focus ring for the selected node/edge.

The inspector is the primary accessible editor; the 3D view is an overview and
navigation aid.

## 11. Phased implementation plan

1. **Static scene**: fixed layout, 8 nodes, 64 edges, node size from `DT`,
   edge thickness from gain, dashed zero edges, reachability colours.
2. **Camera and picking**: orbit, zoom, projection, hover, click selection,
   reset view.
3. **Inspector**: edit `DT/MF/MD/MW`, edit edge gains, numeric entry, reset.
4. **Focus/LOD**: selected-node dimming, focus camera, zero-edge toggle,
   incoming/outgoing edge lists.
5. **Presets**: integrate with the preset manager; animate values on load;
   keep camera/layout out of preset files.
6. **Polish/optional**: OpenGL glow, signal-flow pulses, 2D matrix fallback,
   accessibility pass, performance/DPI testing.

A useful first milestone is a non-interactive "living diagram": it already
communicates the patch structure and can be tested visually before adding
camera and editing complexity.

## 12. Decision log

These are the agreed decisions for the first implementation. Changing one
later is allowed, but should be recorded here with the reason.

| Decision | Choice | Notes |
| --- | --- | --- |
| Zero-edge visibility | All 64 links shown by default; **Show all** toggle can hide zero links. | Selected links remain highlighted. |
| Reachability | Path-based (Option B), `ε = 0.0005`. | Uses parameter target values, not smoothed values. |
| Node positions | Fixed for v1. | Camera presets instead of draggable layouts. |
| Delay size mapping | Log/sqrt radius, minimum size, numeric label. | Keeps short delays visible and clickable. |
| Renderer | 2.5D `juce::Graphics` for v1. | OpenGL is a later polish option. |
| UI composition | 3D view + docked inspector + 2D matrix grid fallback. | The grid is the precision/accessibility path. |
| Camera in presets | No. | Camera/layout belong in application settings. |
| Node colour | Status colour + badge/outline. | Do not rely on colour alone. |
| Self-loops | Clickable ring/arc around the node. | Thickness encodes `Ui→Ui`. |
| Edge direction | Arrowheads; optional animated flow. | Flow animation is optional and can be disabled. |
| Port nodes | `U6`/`U7` are fixed-size, distinct shapes. | Only delays use radius = delay time. |
| Parameter identity | Stable `PathBuilder` parameter IDs. | Never key the scene off display labels. |
| First milestone | Non-interactive "living diagram". | Fixed layout, sizes, thicknesses, dashed zeros, status colours. |

## 13. Risks

- **Hairball**: 64 edges can overwhelm; the selected-node/focus modes are not
  optional polish, they are required for usability.
- **Precision**: clicking a thin 3D edge is hard; the inspector and 2D grid are
  necessary for exact values.
- **Disorientation**: rotation and fly-to can lose the user; provide reset,
  breadcrumbs, and constrained pitch.
- **Accessibility**: a 3D-only interface is not sufficient; keep a 2D fallback.
- **Performance**: not a concern at this scale, but avoid unnecessary 60 Hz
  repaints and per-frame allocations.
- **Parameter stability**: the visual node/edge IDs must be derived from the
  stable parameter paths, not display labels, so presets and automation keep
  working if the UI is re-skinned.
- **Regeneration**: if the Faust project is regenerated, verify the 89
  parameter paths still match; otherwise the cloud will show stale mappings.
