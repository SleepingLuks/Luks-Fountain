# Audio capture and renderer architecture — snapshot 0.6.0

## Implemented in source

- Dedicated Win32 desktop host and DirectComposition / Direct2D renderer.
- WASAPI shared-mode loopback capture from the default render endpoint.
- Event-driven capture on a dedicated worker thread, separate from Explorer's window/render thread.
- Device mix-format inspection for PCM and IEEE float streams.
- Sample conversion for 8-, 16-, 24-, and 32-bit PCM plus 32-bit float.
- Multi-channel to mono downmix.
- Thread-safe rolling audio sample history.
- 2048-point radix-2 Cooley-Tukey FFT with a Hann window.
- 56 logarithmically spaced frequency bands from 35 Hz to 16 kHz, limited by the endpoint Nyquist frequency.
- Magnitude normalization, a -60 dB display floor, and attack/release smoothing.
- Four rendering styles: spectrum bars, captured waveform, radial spectrum, and fountain-style spectrum with audio-level particles.
- Windhawk 1.7.3-compatible settings for mode, sensitivity, height, visible band count, FPS, opacity and palette.
- Settings reload through `Wh_ModSettingsChanged` without restarting audio capture.
- Explicit silent-packet handling and orderly capture shutdown.

## What the bars mean

The bars respond to real system playback captured from the default Windows output endpoint. The newest 2048 mono samples are zero-padded during startup, multiplied by a Hann window, and transformed with an in-place radix-2 FFT. Positive-frequency bins are grouped into 56 logarithmic bands. Each band's peak magnitude is converted to a dB level with a -60 dB floor, then smoothed with faster attack and slower release.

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
- The 2048-sample window limits low-frequency resolution and introduces the usual FFT time/frequency trade-off.
- Band aggregation currently uses the peak FFT-bin magnitude, not perceptual loudness weighting.
- The Wave mode uses the rolling time-domain history; the other three modes use FFT band levels.
- The Fountain particles are visual accents placed at current band peaks; they are not a physical particle simulation.
- App-specific capture, endpoint selection, custom positioning and advanced performance controls remain future work.
