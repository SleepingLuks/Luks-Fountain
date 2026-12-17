# Changelog

## 0.3.0 — 2026-12-17

- Added hardware D3D11 device creation. WARP is deliberately not used because composition swap chains do not support software drivers.
- Added DirectComposition target, visual, and flip-sequential composition swap chain.
- Added Direct2D rendering into the composition surface.
- Added transparent rendering and a static red bar test pattern (not audio-reactive).
- Added a 30 FPS render timer, resize handling, and renderer teardown.
- Reduced the shell-probe message timeout and ensured the worker message queue exists before startup signaling.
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
