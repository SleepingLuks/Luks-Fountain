# Luks Fountain

A Windows desktop audio visualizer designed to render behind desktop icons, stay click-through, and recover cleanly when Explorer restarts.

## Target

- Windows 11
- Windhawk **1.7.3** compatibility for the first integration
- C++23 / Win32
- WASAPI system-audio capture
- Real FFT-based spectrum analysis

## Compatibility decision

Windhawk 1.7.3 uses the classic model: a C++ mod is compiled to a DLL and loaded into the processes selected by its metadata. The newer dedicated Tool Mod workflow is not part of the 1.7.3 baseline. Luks Fountain therefore starts as a classic Explorer-targeted mod; no undocumented launcher command or newer-only API is assumed.

## Visual modes

- Bars
- Wave
- Circular
- Fountain

## Development snapshots

| Snapshot | Scope |
| --- | --- |
| 0.1.0 | Project baseline, compatibility contract, architecture and lifecycle scaffold |
| 0.2.0 | Desktop host-window lifecycle and behind-icons placement |
| 0.3.0 | WASAPI capture and audio-frame pipeline |
| 0.4.0 | FFT spectrum and first real visual mode |
| 0.5.0+ | Remaining modes, settings, recovery and performance tuning |

## Engineering rules

- No fake spectrum or decorative animation presented as live audio data.
- Keep audio capture, rendering, and window lifecycle separated.
- Never block Explorer's UI thread with capture or rendering work.
- Window must be non-activating and click-through.
- Recreate desktop integration after Explorer restarts.
- Every snapshot states what is implemented and what has actually been tested.

## Build and validation

The initial source is a Windhawk mod entry-point scaffold. It must be compiled in Windhawk 1.7.3 on the target Windows machine before claiming compatibility. GitHub commits do not substitute for a local compile/run test.

## License

MIT. See [LICENSE](LICENSE).
