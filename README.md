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
| 0.3.0 | DirectComposition rendering surface and first visible test pattern | Planned |
| 0.4.0 | WASAPI capture and audio-frame pipeline | Planned |
| 0.5.0 | FFT spectrum and first real visual mode | Planned |
| 0.6.0+ | Remaining modes, settings, recovery and performance tuning | Planned |

## Compatibility notes

Windhawk 1.7.3 uses classic C++ mods loaded into the processes selected by mod metadata. Luks Fountain targets Explorer and does not assume the newer dedicated Tool Mod workflow.

Recent Windows 11 builds use a raised desktop composition topology. The source detects the classic WorkerW and raised-desktop layouts separately. On the raised layout, correct window placement alone is not enough: visible pixels require DirectComposition. That renderer is a separate snapshot.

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
