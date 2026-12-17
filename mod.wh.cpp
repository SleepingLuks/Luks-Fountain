// ==WindhawkMod==
// @id              luks-fountain
// @name            Luks Fountain
// @description     Desktop audio visualizer behind desktop icons
// @version         0.1.0
// @author           SleepingLuks
// @include         explorer.exe
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
Initial compatibility scaffold for Windhawk 1.7.3.

This snapshot only verifies the classic mod entry-point shape. It does not
create a desktop window, capture audio, or draw a spectrum yet.

The next snapshot will add the desktop host-window lifecycle. Audio capture
and rendering will be implemented in separate worker components so Explorer's
UI thread is never used for blocking work.
*/
// ==/WindhawkModReadme==

#include <windows.h>

BOOL Wh_ModInit() {
    Wh_Log(L"Luks Fountain 0.1.0: module initialized in Explorer");
    return TRUE;
}

void Wh_ModUninit() {
    Wh_Log(L"Luks Fountain 0.1.0: module unloaded");
}
