# Desktop host and renderer architecture — snapshot 0.3.0

## Implemented in source

- Dedicated Win32 message-loop thread; Explorer's UI thread is not used for window work.
- Probe for the classic WorkerW desktop layer and Windows 11 raised-desktop topology.
- Attach the host below the desktop icon view and cover the virtual-screen bounds.
- Non-activating host styles and requested click-through behavior.
- Direct3D 11 hardware device (no WARP fallback; composition swap chains do not support software drivers).
- DirectComposition target and flip-sequential composition swap chain.
- Direct2D device context drawing into the swap-chain surface.
- Transparent clear plus a restrained red static bar test pattern.
- Timer-driven rendering at approximately 30 frames per second.
- Resize handling and renderer resource teardown.
- Display/settings and TaskbarCreated re-attachment triggers.
- Bounded startup probing and orderly worker-thread shutdown.

## Test pattern is not audio

The bars are deterministic geometry used only to validate that transparent DirectComposition pixels can be rendered through the desktop host. They do not represent system audio. WASAPI loopback capture, app-specific capture, FFT analysis, and audio-reactive modes are not implemented yet.

## Composition notes

DirectComposition supports composition targets on either top-level or child HWNDs, including layered windows. The renderer binds to the mod-owned child host window, not to the Explorer-owned Progman window. The composition swap chain uses the required flip-sequential model and stretch scaling.

## Known limitations / validation still required

- This source has not yet been compiled in Windhawk 1.7.3 or run on the target PC.
- The raised-desktop / WorkerW arrangement relies on undocumented Explorer behavior.
- The exact z-order and click-through behavior must be verified on the target Windows build.
- One swap chain spans the virtual desktop; mixed-DPI and multi-monitor layouts need testing.
- The static pattern is intentionally temporary and should be replaced by the audio pipeline after renderer validation.
- If DirectComposition or hardware D3D11 initialization fails, the host remains loaded but logs the HRESULT and does not display the test pattern.
