# Architecture

## Host process

The 1.7.3-compatible integration is a classic Windhawk C++ mod targeting
`explorer.exe`. Do not use the newer dedicated Tool Mod APIs or assume that
Windhawk launches a standalone worker executable.

The module must keep Explorer's UI thread responsive. Window creation,
audio capture, analysis, and rendering must have explicit ownership and
shutdown paths.

## Desktop surface

The intended surface is a transparent, non-activating, click-through window
placed below the desktop icon view. A WorkerW/Progman-based desktop-host
approach is a candidate implementation, not yet validated in this repository.
The implementation must be tested against Windows 11 Explorer behavior,
multiple monitors, display changes, and Explorer restarts before being
considered complete.

Required window properties:

- Does not activate or steal keyboard focus.
- Does not intercept mouse input intended for desktop icons.
- Stays behind the icon view and above the wallpaper.
- Recreates itself after the desktop shell is restarted.
- Cleans up its window and resources when the mod unloads.

## Audio pipeline

Planned pipeline:

1. WASAPI loopback capture reads the selected render endpoint.
2. Capture worker writes timestamped PCM frames into a bounded, thread-safe
   buffer.
3. Analysis worker computes a windowed FFT and produces normalized bands.
4. Renderer consumes the latest spectrum without waiting for capture.
5. If capture is unavailable, the visualizer reports an inactive state rather
   than inventing audio-reactive values.

Capture and analysis must not block Explorer's UI thread. Buffering must be
bounded so latency cannot grow without limit.

## Rendering

The initial renderer target is a lightweight Win32/D3D11 surface. Rendering
must adapt to monitor resolution and DPI, and must cap its frame rate.
The renderer will consume analyzed spectrum data only; it will not fabricate
a waveform when no audio samples are available.

## Configuration

Settings will cover source endpoint, sensitivity, band count, visual mode,
palette, opacity, scale, position, and frame-rate cap. Defaults must be safe,
and malformed values must be clamped.

## Recovery and validation

The host must detect desktop-window destruction and Explorer restart. Every
worker needs a stop signal and bounded shutdown. No detached thread may retain
references to unloaded mod state.

Validation checklist for later snapshots:

- Windhawk 1.7.3 compile.
- Windows 11 startup and Explorer restart.
- Desktop icon click-through and focus behavior.
- Multiple displays and DPI changes.
- WASAPI device unavailable / changed.
- No-audio state and high CPU load.
- Repeated enable/disable without orphaned windows or threads.
