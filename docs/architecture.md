# Audio capture and renderer architecture — snapshot 0.4.0

## Implemented in source

- Dedicated Win32 desktop host and DirectComposition / Direct2D renderer.
- WASAPI shared-mode loopback capture from the default render endpoint.
- Event-driven capture on a dedicated worker thread, separate from Explorer's window/render thread.
- Device mix-format inspection for PCM and IEEE float streams.
- Sample conversion for 8-, 16-, 24-, and 32-bit PCM plus 32-bit float.
- Multi-channel to mono downmix.
- Thread-safe rolling audio sample history.
- 56 bars calculated from the recent sample history using RMS amplitude.
- Explicit silent-packet handling and orderly capture shutdown.

## What the bars mean

The bars now respond to real system playback captured from the default Windows output endpoint. Each bar summarizes a slice of recent audio samples. This is a time-domain amplitude display, not a frequency spectrum. FFT and frequency-separated bass/mid/treble bands are not implemented yet.

## Capture behavior

WASAPI loopback opens the default render endpoint in shared mode with the loopback and event-callback flags. The capture thread drains packets through the IAudioCaptureClient GetBuffer/ReleaseBuffer pair and copies samples into a bounded ring buffer. The packet is released promptly on the same thread that acquired it.

Only the system mix from the default playback endpoint is captured. Selecting a specific application or a non-default output device is not implemented.

## Known limitations / validation still required

- This source has not yet been compiled in Windhawk 1.7.3 or run on the target PC.
- The audio endpoint's mix format must be one of the explicitly supported PCM / float formats; unsupported formats are logged.
- Changing or removing the default audio endpoint after capture starts can stop capture; automatic endpoint reconnection is not implemented.
- The raised-desktop / WorkerW arrangement relies on undocumented Explorer behavior.
- Exact z-order and click-through behavior must be verified on the target Windows build.
- One swap chain spans the virtual desktop; mixed-DPI and multi-monitor layouts need testing.
- FFT, frequency bands, app-specific capture, settings UI, and the other visual modes remain future work.
