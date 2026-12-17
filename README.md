# Luks Fountain

A Windows desktop audio visualizer designed to render behind desktop icons, stay click-through, and recover cleanly when Explorer restarts.

## Target

- Windows 11
- Windhawk **1.7.3** compatibility for the first integration
- C++ / Win32
- WASAPI system-audio capture
- Real FFT-based spectrum analysis

## Visual modes

- Bars
- Wave
- Circular
- Fountain

## Development snapshots

| Snapshot | Scope | Status |
| --- | --- | --- |
| 0.1.0 | Project baseline and Windhawk compatibility contract | Committed |
| 0.2.0 | Desktop host-window lifecycle and shell-topology detection | Source committed; target-PC validation pending |
| 0.3.0 | DirectComposition + Direct2D renderer and static test pattern | Source committed; compile/runtime validation pending |
| 0.4.0 | WASAPI system loopback capture and recent-amplitude renderer | Committed |
| 0.5.0 | 2048-point FFT, logarithmic 56-band spectrum, attack/release smoothing | Committed |
| 0.6.0 | Bars, Wave, Circular and Fountain modes; configurable sensitivity, height, bands, FPS, opacity and palette | Source committed; compile/runtime validation pending |
| 0.7.7 | restrict build to 64-bit Explorer (amd64) to avoid an unintended 32-bit link pass; retain explicit Windows linker libraries | Source committed; target-PC validation pending |
| 0.7.6 | explicit Windhawk linker flags for COM, GDI, D3D11, DirectComposition, Direct2D, DXGI and KS media GUID libraries; all 0.7.5 functionality retained | Source committed; compile/runtime validation pending |
| 0.7.5 | removal of libc++ array/algorithm/complex header dependencies to avoid Windhawk preamble recursion; drag positioning on the desktop, automatic left/right edge snapping, scale control, saved placement and periodic audio/renderer recovery | Source committed; compile/runtime validation pending |

## Compatibility notes

Windhawk 1.7.3 uses classic C++ mods loaded into the processes selected by mod metadata. Luks Fountain targets Explorer and does not assume the newer dedicated Tool Mod workflow.

The host detects classic WorkerW and Windows 11 raised-desktop layouts. Snapshot 0.3.0 adds a DirectComposition composition swap chain and a Direct2D renderer attached to the host child window. Snapshot 0.4.0 captures the default playback endpoint through WASAPI shared-mode loopback. Snapshot 0.5.0 applies a Hann window and a 2048-point radix-2 FFT, then maps the positive-frequency spectrum into 56 logarithmically spaced bands from 35 Hz up to 16 kHz (or the endpoint's Nyquist limit). Band levels use a -60 dB display floor and attack/release smoothing. Snapshot 0.6.0 adds four selectable render styles and Windhawk settings for sensitivity, height, band count, frame rate, opacity and color palette. Snapshot 0.7.5 removes the problematic standard-library dependencies from the FFT and clamping code. Snapshot 0.7.7 restricts the mod to the 64-bit Explorer architecture, avoiding a 32-bit build pass for a desktop-only Explorer mod. Snapshot 0.7.6 explicitly passes the required Windows import libraries through Windhawk's `@compilerOptions` metadata because the MinGW/LLD toolchain does not resolve the MSVC-style `#pragma comment(lib, ...)` directives used previously. Snapshot 0.7.3 lets the user drag the visualizer directly over its visible area, snaps it to the left or right desktop edge when released near that edge, stores its position in Windhawk local storage, and adds a scale setting. Press Ctrl+Alt+F10 to hide the visualizer instantly; press it again to show it without stopping audio capture. A lightweight recovery timer retries audio capture after WASAPI exits and recreates the renderer after device/target failures. Settings metadata uses only the `$name`, `$description` and `$options` keys supported by Windhawk 1.7.3. Capture runs on its own thread and does not block Explorer's window thread. The D3D11 renderer requires a hardware device; it does not use WARP because composition swap chains do not support software drivers.

## Engineering rules

- No fake spectrum or decorative animation presented as live audio data.
- Keep audio capture, analysis, rendering, and window lifecycle separated.
- Never block Explorer's UI thread with capture or rendering work.
- Host window must not activate and must allow desktop interaction.
- Re-probe the desktop shell after relevant shell/display changes.
- Every snapshot states what is implemented and what has actually been tested.

## Build and validation

The source is intended to be compiled by the Windhawk editor on the target machine. A GitHub commit alone is not proof that it compiles or runs on the user's Windows installation. Each snapshot will state exactly what has and has not been tested.

## License

MIT. See [LICENSE](LICENSE).
