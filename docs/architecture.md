# Desktop host architecture — snapshot 0.2.0

## Implemented in source

- Dedicated Win32 message-loop thread; Explorer's UI thread is not used for window work.
- Probe for the classic WorkerW desktop layer.
- Detect the Windows 11 raised-desktop topology using
  `WS_EX_NOREDIRECTIONBITMAP` on Progman.
- On classic topology, attach as a child of the WorkerW sibling after the
  desktop icon host.
- On raised topology, attach as a child of Progman and position immediately
  below `SHELLDLL_DefView`.
- Virtual-screen bounds are mapped into the selected parent client space.
- The host is non-activating and requests click-through behavior.
- Handles display/settings changes and the `TaskbarCreated` broadcast by
  re-probing and re-attaching.
- Retries desktop-layer discovery during startup and joins the worker thread
  during mod unload.

## Important rendering constraint

On current raised-desktop Windows 11 builds, ordinary GDI painting and
redirection-surface approaches may not be composed for child windows of
Progman. The next rendering stage must use DirectComposition and a flip-model
composition surface. This snapshot intentionally creates an empty host and
does not claim to display pixels or audio visualization.

## Known limitations / validation still required

- The desktop host topology uses undocumented Explorer behavior and can vary
  across Windows servicing builds.
- The host currently creates one surface spanning the virtual desktop; per-
  monitor surfaces and mixed-DPI validation are not implemented.
- Click-through behavior must be checked on the target Windows build.
- Explorer restart behavior depends on Windhawk unloading/reloading the mod;
  no independent watchdog is included.
- The source has not yet been compiled or run on the target PC. Do not treat
  the code as verified until Windhawk 1.7.3 compiles it and the desktop test
  passes.
