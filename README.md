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
| 0.4.0 | WASAPI system loopback capture and recent-amplitude renderer | Source committed; compile/runtime validation pending |
| 0.5.0 | FFT spectrum and first frequency-reactive mode | Planned |
| 0.5.0 | FFT spectrum and first real audio-reactive mode | Planned |
| 0.6.0+ | Remaining modes, settings, recovery and performance tuning | Planned |

## Compatibility notes

Windhawk 1.7.3 uses classic C++ mods loaded into the processes selected by mod metadata. Luks Fountain targets Explorer and does not assume the newer dedicated Tool Mod workflow.

The host detects classic WorkerW and Windows 11 raised-desktop layouts. Snapshot 0.3.0 adds a DirectComposition composition swap chain and a Direct2D renderer attached to the host child window. Snapshot 0.4.0 captures the default playback endpoint through WASAPI shared-mode loopback. Bars display the recent mono amplitude history; they are genuinely driven by captured system audio, but are not frequency bands because FFT has not been added yet. Capture runs on its own thread and does not block Explorer's window thread. The D3D11 renderer requires a hardware device; it does not use WARP because composition swap chains do not support software drivers.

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
