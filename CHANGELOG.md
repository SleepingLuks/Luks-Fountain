# Changelog

## 0.7.8
- Remove MSVC-specific `#pragma comment(lib, ...)` directives that Clang reports as unknown pragmas.
- Keep the Windhawk `@compilerOptions` linker flags as the single source of linker-library configuration.
- Update the embedded snapshot label to 0.7.8.
- Source committed; Windhawk compile/runtime validation pending.


## 0.7.7
- Declare `@architecture amd64` because the mod targets 64-bit Windows Explorer only.
- Avoid an unnecessary 32-bit build/link pass, which produced x86 stdcall symbols (`_CoInitializeEx@8`, `_D3D11CreateDevice@40`) despite the editor's x64 target flags.
- Retain the explicit Windows import-library options from 0.7.6.
- Source committed; Windhawk compile/runtime validation pending.


## 0.7.6
- Add Windhawk `@compilerOptions` linker flags for COM (`ole32`), GDI (`gdi32`), D3D11, DirectComposition, Direct2D, DXGI, UUID definitions, and KS media format GUIDs (`ksuser`).
- Keep the existing renderer, WASAPI capture, visual modes, drag positioning, edge snapping, hotkey, and recovery logic unchanged.
- Source committed; Windhawk 1.7.3 compile/runtime validation pending.


## 0.7.5
- Replace `std::array`, `std::complex`, and `std::min/max` with local equivalents and fixed buffers.
- Remove the libc++ headers implicated in Windhawk's recursive preamble failure.


## 0.7.4
- Define `NOMINMAX` before Windows SDK headers and include C++ standard headers first.
- Avoid Windows `min`/`max` macro collisions and stabilize libc++ header parsing in Windhawk's Clang toolchain.


## 0.7.3
- Use explicit `std::min<float>` for visualizer width calculations.
- Convert proposed drag coordinates to `int` before clamping with explicit `std::min<int>` / `std::max<int>`.
- Keep drag positioning, edge snapping, and saved placement unchanged.

## 0.7.2
- Explicitly cast Win32 mouse-coordinate values to `int` before `std::min`/`std::max` calculations.
- Convert client dimensions once and reuse them for drag math.


## 0.7.1
- Fixed Direct2D device creation by using an explicit ID2D1Factory1.
- Fixed drag-coordinate std::min/std::max type mismatches.
- Removed an unused drag variable.
- Kept the existing drag, edge-snap, recovery, and Ctrl+Alt+F10 behavior.

## 0.7.0 — 2026-12-17

- Added global Ctrl+Alt+F10 hotkey to instantly hide/show the visualizer without stopping audio capture.

- Added direct drag positioning by grabbing the visible visualizer area; desktop icons and other uncovered desktop areas remain click-through.
- Added automatic snapping to the left or right desktop edge when released within 48 pixels.
- Persisted horizontal and vertical placement through Windhawk local storage.
- Added a visualizer scale setting (25-150%).
- Added periodic recovery for failed WASAPI capture sessions and renderer initialization.
- Added automatic retry after Explorer desktop topology changes and renderer/device failures.
- Compile/runtime validation in Windhawk 1.7.3 on the target PC is pending.


## 0.6.0 — 2026-12-17

- Added selectable Bars, Wave, Circular and Fountain render modes.
- Wave draws the captured time-domain waveform; the other modes use the live FFT spectrum.
- Added Windhawk settings for sensitivity, visual height, visible band count, FPS, opacity and color palette.
- Added live settings reload through Wh_ModSettingsChanged.
- Kept settings metadata compatible with Windhawk 1.7.3 (only $name, $description and $options).
- Compile/runtime validation in Windhawk 1.7.3 on the target PC is pending.

## 0.5.0 — 2026-12-17

- Added a 2048-point in-place radix-2 Cooley-Tukey FFT.
- Added a Hann window and sample-rate-aware frequency-bin mapping.
- Replaced time-domain RMS bars with 56 logarithmically spaced frequency bands (35 Hz to 16 kHz, limited by Nyquist).
- Added magnitude normalization, a -60 dB display floor, and attack/release smoothing.
- Tracks the number of valid samples so the FFT window is correctly zero-padded during startup.
- Compile/runtime validation in Windhawk 1.7.3 on the target PC is pending.

## 0.4.0 — 2026-12-17

- Added WASAPI shared-mode loopback capture from the default playback endpoint.
- Added a dedicated audio capture thread with event-driven packet processing.
- Added conversion for common PCM integer and 32-bit float mix formats.
- Added multi-channel mono downmix and a synchronized rolling sample buffer.
- Replaced the static test pattern with 56 bars driven by recent captured audio amplitude.
- Added silent-packet handling and orderly capture-thread shutdown.
- This is a time-domain amplitude display, not FFT frequency analysis.
- Compile/runtime validation in Windhawk 1.7.3 on the target PC is pending.

## 0.3.0 — 2026-12-17

- Added hardware D3D11 device creation.
- Added DirectComposition target, visual, and flip-sequential composition swap chain.
- Added Direct2D rendering into the composition surface.
- Added transparent rendering and a static red bar test pattern (not audio-reactive).
- Added a 30 FPS render timer, resize handling, and renderer teardown.
- Compile/runtime validation in Windhawk 1.7.3 on the target PC is pending.

## 0.2.0 — 2026-12-17

- Added a dedicated Win32 host-window thread.
- Added classic WorkerW and Windows 11 raised-desktop topology detection.
- Added virtual-screen placement behind the desktop icon view.
- Added non-activation and click-through window styles.
- Added display/settings and TaskbarCreated re-attachment triggers.
- Added startup retries and orderly thread/window teardown on mod unload.
- No renderer or audio capture yet; raised-desktop rendering requires the DirectComposition stage.
- Compile/runtime validation on the target PC is pending.

## 0.1.0 — 2026-12-17

- Established the Luks Fountain repository baseline.
- Documented Windhawk 1.7.3 compatibility constraints.
- Added the classic Explorer-targeted Windhawk mod entry-point scaffold.
- Recorded the intended desktop-window, WASAPI, FFT, and rendering architecture.
- Compile/runtime validation on the target PC is pending.
