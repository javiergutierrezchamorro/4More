// 4MoreUpdate.h — check for new version / self-update (Build 17.21)
// ---------------------------------------------------------------------------------------
// The surface 4More.cpp consumes. The worker thread lives entirely inside
// 4MoreUpdate.cpp; it posts WM_APP_UPDATEDONE when done (wParam = started
// from the menu, lParam = the server actually answered).
// 17.13: the check compares the Windows VERSIONINFO resource of this
// architecture's ZIP member against the running EXE's (strictly-newer gate);
// g_szUpdVer carries the remote version text for the "%s" skeletons.
#pragma once
#ifndef _4MORE_UPDATE_H_
#define _4MORE_UPDATE_H_

#include <windows.h>

// 15.11: (WM_APP + 20) is free. One definition here, visible to both TUs.
// (18.17: the comment used to say 4More.cpp's block ends at +19 — it ends at
// +23, WM_APP_ZIPSNAPGONE; +20 stays reserved for this module.)
#define WM_APP_UPDATEDONE (WM_APP + 20)

extern bool  g_bAutoUpdate;               // Preferences > Behavior; INI [4More] UpdateCheck
extern WCHAR g_szUpdResult[512];          // the worker's one-line answer (English Tr() key)
extern WCHAR g_szUpdVer[32];              // remote version text; non-empty only for the "%s" skeletons

void UpdSetNotifyWindow(HWND hWnd);       // WM_CREATE: where WM_APP_UPDATEDONE goes (prompt parent)
bool UpdStart(bool bManual);              // spawn the check worker (true = Help menu, false = startup)
bool UpdStartDownload(void);              // UI thread after Yes: download + stage on a worker
bool UpdAutoDue(void);                    // opt-in + the 7-day throttle
void UpdNoteCheckDone(bool bServerAnswered); // UI thread: burn a throttle day only on a real answer
void UpdApplyStaged(void);                // D1 swap at the next start (before any window exists); read the outcome with UpdSwappedThisStart()
bool UpdSwappedThisStart(void);           // UI thread after InitInstance: was the swap done?
void UpdSetLastCheck(long lEpochSeconds); // INI round trip
long  UpdGetLastCheck(void);

#endif // _4MORE_UPDATE_H_
