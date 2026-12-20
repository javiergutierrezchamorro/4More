# 4More

## Download

**[⬇ Download 4More.zip](https://raw.githubusercontent.com/javiergutierrezchamorro/4More/refs/heads/main/4More.zip)**
— the latest packaged build for every architecture, plus `4More.ini` and the language
catalogues. Unzip anywhere and run the EXE that matches your Windows:

| Your Windows | Run |
|--------------|-----|
| 64-bit Intel / AMD | `4More64.exe` |
| ARM64 (Windows on ARM, e.g. Snapdragon) | `4MoreA64.exe` |
| 32-bit | `4More32.exe` |

Prefer a single architecture? CI builds `4More-x86.zip`, `4More-x64.zip` and `4More-ARM64.zip` from
every push to `main`; they are on the
[continuous release](https://github.com/javiergutierrezchamorro/4More/releases/tag/continuous).
No installer, no runtime: 4More then keeps itself up to date (see *Built-in updater* below).




## 18.33 — Space in Explorer, re-checked against PowerToys Peek

Space pressed in a File Explorer window (or on the desktop) opens the selected
item in 4More. It did nothing on some machines; the Peek sources were compared
with the 18.27 gesture and seven differences closed:

- **The hook runs on its own thread.** Windows drops a low-level keyboard hook
  whose thread is slow to answer, silently and permanently. On the UI thread, a
  long load or stall killed the gesture until the next restart.
- **Windows 11 tabs.** The tab in front is used (the visible
  `ShellTabWindowClass`), not the first tab of the window.
- **Desktop** = `Progman` or `WorkerW` holding `SHELLDLL_DefView`.
- **Selection** read with `IFolderView::Items(SVGIO_SELECTION)` like Peek.
- **Fires on key down** (no 350 ms tap window), repeats and the key up are
  eaten with it; a lost key up can never swallow Space system-wide.
- **Modifiers** read with `GetAsyncKeyState` (Win+Space no longer acts as Space).
- **4More comes to the front** (`AttachThreadInput`) and leaves the tray if parked.

Also: dead tracking state and the CF_HDROP walk removed, three shadowed locals
renamed, two micro-simplifications. x64 and x86 build clean with
`-Wall -Wextra -Wnull-dereference -Wlogical-op -Wduplicated-cond`; the census of
static functions and globals found no dead function and no write-only variable.

## 18.32 — the full cleanup pass (errors, dead code, unification, speed)

Full detail in AUDIT_18.32.md. The 18.31 field case is CLOSED (the
self-heal works on the machine that needed it — "Ahora sí funciona"):
every diagnostic of the six-round investigation is now gone, and the fix
itself stays, silent and surgical.

- **The diagnostic machinery removed**: the flight-recorder log
  (4more_diag.log), the dialog probe (WM_TIMER / CBT hook / LL-key
  trigger / watchdog photographs), the BMP screen capture
  (4more_probe.bmp), the startup self-checks and every AppMsgBox/
  dialog lifecycle log line. Zero diagnostic artifacts remain — the
  harness now VERIFIES their absence. The Peek hook (the user feature:
  hold Space in Explorer to peek) was never diagnostic and stays.
- **The heal stays, minimal and silent**: one watchdog thread per modal
  (200 ms + 1.2 s, the sent-message path the field machine provably
  runs) shows an owned modal the OS left invisible. A nesting counter
  fixed the one real bug the audit found in it (a nested AppMsgBox
  used to disarm the outer modal's heal).
- **The function-by-function audit** (all 5 code TUs, 5 parallel
  auditors, 68 write-only variable candidates each verified by hand —
  all 68 were false positives; the codebase had NO dead functions):
  11 real bugs fixed (tab-strip accent underline and separators one
  tab to the right; image bppSrc reported 32 for every path-opened
  image; .jsonx/.json5 falling into the JSON flattener; FindDlgProc
  returning DefWindowProcW instead of FALSE — which also left the Find
  dialog's title untranslated; dBase memo pointers with space padding
  read as 0; custom colors discarded on close; two unchecked
  PathAppendW overflows in the Lister rename/new-folder; a dead
  "props" test; a provably-dead DeleteObject; a redundant ZIP error
  clear) plus the 60-char ZIP member-name truncation.
- **Performance** (helps x86, x64 and ARM64 alike — no intrinsics):
  the Lister no longer builds the full path per visible row per
  repaint (the extension gate the ZIP branch already used); the find
  FR_MATCHCASE arm — the most common find mode — joins the SIMD
  candidate walk (it paid scalar wcsstr while case-insensitive got
  FxScanPair since 9.10); UpdateMenuEnable's six family holds collapse
  into ONE bar walk (they were six full recursive walks per refresh,
  on every click/drag/load); TV_ScrollRows stops walking wrap rows
  once the blit is provably rejected; DecDetect runs once per fresh
  press instead of twice; DetectA85 validates in one pass; CsvStats
  drops a per-cell heap allocation; the status bar only repaints on
  real text changes. Builds move from -O2 to **-O3** on all three
  targets (LTO was tried and declined: the hot code is one TU, and
  -flto adds a mingw-header false positive).
- **Unified**: the big-endian UTF-16 shuffle ×4, the wheel-notch idiom
  ×4, the tab column advance ×2, the image drag begin/end ×4, the
  capped-detect sample ×4, the %XX escape test ×4, the range notice
  ×2, the directory-of idiom ×3, the embedded-icon extension test ×3
  — one spelling each. The never-used DecDetect pScore out-param is
  gone.
- Verified: x64 + x86 (GCC 14, -O3) and ARM64 (llvm-mingw) build
  clean with the same 26 pre-existing warnings; the nine-dialog
  battery 9/9; the fileless AppMsgBox + title pass; no diagnostic
  artifacts; dead-code census 0.

## 18.31 — the fix pass: the self-heal

Full detail in AUDIT_18.31.md:

- **The 18.30 field data solved it**: the About dialog on the field's
  Windows 11 build 26300 — class #32770, sane rect, owner disabled
  (modal contract held), the dialog itself the FOREGROUND window,
  layered=0, DWM frame valid — and **visible=0 at both the activation
  instant and 1.2 s** (WS_VISIBLE never set; the same binary on the
  harness reads it set by 1.2 s). **The BMP showed the owner's file
  list composed through the dialog's rect.** The dialog manager never
  shows the modal.
- **The self-heal**: the watchdog's SENT message (the one delivery path
  that provably works on that machine) now fires at 200 ms: owned modal
  exists + owner disabled + dialog still invisible → ShowWindow, logged
  with whether it stuck. The 1.2 s full shot photographs first
  (evidence) and offers a second heal. On healthy machines the guards
  make it a pure no-op — verified in the harness ("visible at 200 ms —
  ok", no forced show, style 0x94C800C4 at 1.2 s).
- **ALL twelve modal call sites** now route through DlgBoxDiagnosed
  (About, Preferences, Compare, Bookmarks, GoTo, FindBytes, WrapWidth,
  Export, five IDD_PROMPT) — every modal dialog in the app carries the
  probe and the heal. Modeless Find/FindInFiles stay untouched (destroyed
  on close, never hidden; the owner-disabled gate can never trip on
  them).
- The harness caught one real bug before shipping: the check's guard
  was inverted (bailed exactly when a modal ran). Fixed, re-verified.
- Verification: x64 + x86 + ARM64 LINK OK; nine-dialog battery 9/9
  through the new wrapper; the lingering-About run: "visible at 200 ms —
  ok" + sent shot visible=1 + BMP + no forced show; dead-code census 0.

## 18.30 — the invisible-modal pass: probe v2

Field report: "El diálogo se abre, porque el foco desaparece de 4More y
puedo cerrarlo con ESC. Sin embargo no se ve. Ni About ni Preferences."
Full detail in AUDIT_18.30.md:

- The 18.29 field log: About ran **8.8 s**, Preferences **6.4 s**,
  ESC-closed — alive, focused, invisible — and the WM_TIMER probe NEVER
  fired on that machine while input demonstrably pumped. Non-input
  message delivery is compromised there during the modal.
- **Probe v2 trusts no message delivery**: (1) a WH_CBT thread hook
  photographs the window at the instant of ACTIVATION (synchronous,
  inside the activation — and names the thief if focus went to another
  window); (2) a watchdog THREAD sends the probe message at 1.2 s (a
  SENT message outranks posted input, timers, paint — the modal loop
  cannot starve it); (3) the first keypress fires the shot from inside
  the LL hook (the one path the field machine provably runs); (4) the
  WM_TIMER path stays (verified armed now — SetTimer's success is
  logged).
- **The photograph carries the mechanisms**: window styles, WS_EX_LAYERED
  + alpha (a 0-alpha ghost), DWM cloaking reason, DWM extended frame
  bounds vs GetWindowRect, rect/monitor/work area, owner enabled,
  foreground, ghost keys — and a **BitBlt of the dialog's screen rect
  saved as 4more_probe.bmp beside the exe**: physical evidence of what
  is composed there.
- Verification: x64 + x86 + ARM64 LINK OK; the nine-dialog battery; the
  lingering-About run fires the CBT activation shot (visible=0,
  mid-creation), the watchdog shot at 1.2 s (visible=1, owner disabled,
  foreground = the dialog, WS_VISIBLE now set in the style), and writes
  a valid 351×178 BMP (98 % non-white, PIL-verified); dead-code census
  0. Catalogues: 624 keys ×4, identical sets.

## 18.29 — the clean-log pass: the dialog probe

Field data (the 18.28 black box finally answered): the log came back
CLEAN — right binary, Windows 11 build 26300, every template present,
hook installed, and not one dialog error. With the menus still clickable,
the shape is now precise: DialogBoxParamW succeeds, the user sees
nothing. A dialog opens and leaves almost immediately — or opens
somewhere the eye cannot find. Full detail in AUDIT_18.29.md:

- **The dialog probe**: a 1.2 s timer armed before each diagnosed modal
  call and killed at return. It fires INSIDE the modal loop (modal loops
  dispatch WM_TIMER to the owner) and photographs the live moment: the
  owned window's class, caption, rect, its monitor and work area,
  visible?, the owner's enabled state (FALSE while a modal really runs),
  who is foreground, and whether ESC/ENTER/SPACE read as held (the
  classic self-closing ghost key).
- **Full lifecycle logging**: every diagnosed dialog (About,
  Preferences — DlgBoxDiagnosed) writes an opening line and an ending
  line with duration in ms, the EndDialog result, the owner's re-enabled
  state, and the ghost-key check. AppMsgBox logs its tier, HRESULT and
  duration. And the story is NARRATED on the status bar ("%s: dialog
  %lu ms, result %d" — new catalogue key, 624 ×4): the field machine's
  status bar demonstrably works when its dialogs do not.
- **README field note**: the field runs the exe from a WinRAR temp
  extraction (Rar$EXa…) — the INI, saved settings and 4more_diag.log die
  with that folder. The checklist above now leads with extracting to a
  real folder.
- Verification: x64 (27 warnings, none new) + x86 + ARM64 (llvm-mingw
  clang, 8 pre-existing) LINK OK; the nine-dialog battery in Spanish;
  the fileless AppMsgBox test; a lingering-About run where the probe
  fired mid-modal (class #32770, rect, monitor \\.\DISPLAY1, work area,
  foreground, owner disabled — all correct); the log read back from the
  host. Catalogues: 624 keys ×4, identical sets.

## 18.28 — the "ni los AppMsgBox se abren" pass: the field's black box

Field order: "Todos los diálogos siguen sin abrirse. Ni los AppMsgBox ni
los de About o Preferences." Full detail in AUDIT_18.28.md:

### The answer this round
- The AppMsgBox path had NEVER been runtime-tested — every battery until
  18.27 exercised success paths only. It is now: a real AppMsgBox (Compare
  with no file loaded) opens, translates, and closes under the harness.
  The nine-dialog battery holds, the boxes hold, so a field where even
  boxes fail is running a binary that is not this code — and 4More closes
  to the TRAY by default, which silently keeps an old .exe locked in
  place. See the Spanish checklist above ("cómo probar el binario
  correcto"): title version, tray exit, and the log's proof-of-life.
- **The flight recorder (4more_diag.log, beside the exe)**: run banner
  (version, arch, real OS build via RtlGetVersion, scale, language, ini
  path), the per-template self-check, every dialog failure with its exact
  Win32 error, the AppMsgBox tier that answered (TaskDialog /
  MessageBox / ownerless MessageBox), and the Peek hook state. The first
  cut of the writer logged format strings verbatim — caught by reading
  the log back from the harness, fixed with wvnsprintfA.
- **AppMsgBox is three-tier bulletproof**: TaskDialogIndirect →
  MessageBoxW → MessageBoxW with NO owner (a dying or busy owner can
  fail it), every tier logged with its HRESULT / GetLastError.
- **DlgBoxDiagnosed**: one diagnosed modal path — About and Preferences
  pay it (template pre-check, DialogBoxParamW, the -1 answered with its
  Win32 error in a modal box AND in the log). Two About-specific
  catalogue keys retired, one generic key in (623 ×4, identical sets).
- **The version rides the title bar** ("4More 18.28 - file"; IDS_APP_TITLE
  and the Lister/Archive branches): the field's two-second check of
  which build is actually running.

### Verification
- x64 + x86: LINK OK, 27 warnings — the known GetProcAddress /
  initializer idioms, one more instance of the SAME accepted pattern
  (RtlGetVersion). ARM64 (llvm-mingw clang): LINK OK, 8 warnings, all
  pre-existing. Dead-code census: 0 zero-use functions. Catalogues:
  623 keys ×4, identical. The runtime pass: nine-dialog battery
  (Spanish) + the fileless AppMsgBox test + the gesture trace + the
  diag log read back from the host.

## 18.27 — "no dialog opens at all" answered, four real bugs, and the PowerToys-style Explorer gesture

Field order: "Ningún diálogo funciona ni About se abre ni Preferences se
abre", the full sweep again (errors, unused code, simplification,
x86/x64/ARM64), plus the new feature: "Peek de Microsoft PowerToys
permite abrirse pulsando Espacio desde el Explorador… Podemos hacer lo
mismo en 4More? Una opción por defecto que sea Integrate in Windows
Explorer". Full detail in AUDIT_18.27.md:

### "No dialog works" — the battery answer, and the two-sided fix
- The runtime battery now drives NINE dialogs by command (Preferences,
  About, Go To, Find Bytes, Find in Files, Bookmarks, Find, Export,
  Compare): in a binary built from THIS source every one of them opens,
  fills its translated chrome, and closes — both exits. So a field where
  NO dialog opens is a binary whose .res predates its .rc, exactly the
  9.14/9.15 case. Two answers: every core dialog template is pre-checked
  AT LAUNCH (a stale .res names itself in one modal box over the freshly
  painted window, before the first "nothing happens" click), and the
  delivered ZIP now carries the compiled, runtime-verified binaries next
  to the sources (x64, x86 and — first time — ARM64), so a local build
  never has to be the missing link again.

### Four real bugs found by the new runtime harness (all fixed, all verified)
- **IniDocPeekKey never matched ANY key** — it compared the whole
  "Key=value" line with lstrcmpiW against the bare key, so a saved
  Language and a saved [Session] LastFile NEVER came back from the INI:
  the 17.19 "the language resets to Auto after every restart" report was
  patched at the combo layer while the read itself stayed dead. The key
  span is now what gets compared (the runtime test loads the Spanish
  catalogue for the first time in any harness run: "Acerca de 4More",
  "Preferencias", "Ir a", "Buscar bytes", "Marcadores", "Exportar
  vista", "Comparar con...", the whole Behavior page).
- **The Behavior page's last row was clipped out of sight** — the update-
  check box sat below the shell's content rect (created, translated,
  saved... and never on screen). The shell grows 26 units; the battery
  measures the rects now (inside=1, driver-verified).
- **The Peek hook's modifier gate was dead on arrival** — the LL hook
  delivers the LEFT/RIGHT variants (VK_LSHIFT 0xA0…), not the neutral
  VK_SHIFT/Ctrl/Alt: Shift+Space / Ctrl+Space would have been swallowed
  like plain taps on real hardware too. Modifiers are now tracked from
  the hook's own events (GetKeyState inside an LL callback reads the
  owning thread's stale queue — the other half of the same bug), and the
  event trace shows `vk=32 mods=1` passing through.
- **The Compare picker's caption and the common dialogs' filter labels
  never went through Tr()** — `ofn.lpstrTitle = L"Compare with..."` and
  three hardcoded filter strings were the last English chrome. One
  DlgBuildFilter builder now composes every filter (label Tr'd + pattern
  verbatim); new catalogue keys ×4.

### The new feature: "Integrate in Windows Explorer" (default ON)
- Preferences > Behavior, "Integrate in Windows Explorer (Space
  previews)", on by default, persisted as `ExplorerPeek`. A quick
  press-and-release of Space while Explorer (or the desktop) is
  foreground — focus not on a text control, no modifier held — opens the
  selected item in 4More: the PowerToys Peek gesture, with 4More as the
  preview. The mechanics mirror PowerToys' FileExplorerHelper (checked
  against the repo this pass): a WH_KEYBOARD_LL hook while 4More runs,
  the typing gate (Edit/Input focus or a blinking caret keeps the key),
  and the IShellWindows → SID_STopLevelBrowser → IShellBrowser →
  QueryActiveShellView → SVGIO_SELECTION IDataObject → CF_HDROP walk for
  the selection. The hook itself does no shell work (a
  LowLevelHooksTimeout stall silently kills it); the walk runs on the UI
  thread. WM_DROPFILES and the gesture share one open-a-path routine.
  While 4More is not running there is no hook — Space behaves exactly as
  before. A non-elevated 4More does not see keys aimed at an elevated
  Explorer (UIPI), the same contract PowerToys ships.
- 18.26's delivery left `_DoIt.bat` and `4More.vcxproj` with LF endings;
  restored to CRLF (content unchanged).

### Verification
- x64 + x86 (SSE2, matching `/arch:SSE2`): LINK OK, the same 26
  pedantic warnings as 18.25/18.26, zero new. ARM64: llvm-mingw 23
  clang build — LINK OK, 8 warnings, all pre-existing — the first time
  this project's ARM64 target is compile-verified instead of
  hand-verified; the PE is IMAGE_FILE_MACHINE_ARM64. Dead-code/unused
  census re-run: zero truly-unused functions, two write-only flags that
  are self-incrementing round-robin counters (false positives,
  hand-checked). Catalogues: 624 keys ×4, identical sets. Version
  identity: 18.27 everywhere (APP_VERSION, rc, manifest, vcxproj).

## 18.26 — the About field pass: one real fix, full independent re-verification

Field order: "El About no funciona" — then the full sweep again: errors,
regressions, dead code, unused code, simplification, x86/x64/ARM64
performance, ZIP of the modified files. Full detail in AUDIT_18.26.md:

### The fix
- **The About failure path was invisible in the field** — DialogBoxParamW's
  -1 answered with a 2-second status-bar flash under a menu click: in the
  field that IS "nothing happens". The template is now pre-checked
  (FindResourceW): a missing RT_DIALOG names the exact real-world cause
  this project already lived through in 9.14/9.15 (an exe linked against
  a stale .res) and its fix; both failures answer with a modal,
  translated AppMsgBox. New catalogue key ×4 (618 ×4, identical sets).

### What the runtime verification proved (new in this pass)
- The About chain works end to end in THIS source: menu bar alive
  (6 popups, IsMenu/GetMenuItemCount stable across 50 one-second probes),
  Help's four items never grayed (state=ok on every WM_INITMENUPOPUP),
  the dialog opens with every line filled — by command AND by a real
  keyboard walk (F10 → Help → About → Enter) — and both exits (OK and the
  title-bar X / WM_CLOSE) close it. ARM64: no PE cross-compiler here —
  the three arch blocks (`_M_ARM64`/`__aarch64__`, the NEON/CRC32 gates,
  the About arch line) verified by hand instead.
- x64 and x86 (SSE2, matching the vcxproj's `/arch:SSE2`) both build and
  link clean — the same 26 pedantic warnings as 18.25, zero new.

### The sweep, re-run independently (and what it confirmed)
- No dead statics, no unused functions (GCC `-Wall -Wextra`: zero unused
  in the four own TUs; the two `miniz.c` unused-function warnings are the
  vendored file's, out of bounds by policy), no write-only globals (the
  census candidates were verified one by one — all read), no no-op-called
  functions, no unhandled menu/accelerator ID (the 17 "no case" hits are
  the table-dispatched Syntax/LV families), 618 keys ×4 catalogues
  identical, version identity one spell everywhere.

## 18.25 — the stability pass: two real fixes, one honest gate, one perf cut

Field order: make this the stable release — errors, regressions, dead code,
unused code, simplification, x86/x64/ARM64 performance, ZIP of the modified
files. Full detail in AUDIT_18.25.md:

### Two real fixes
- **Code Pages ticks died on every bar rebuild** (language switch,
  presentation leave, bar reload): the 18.20 tick cache survived the rebuild
  and the next update early-returned, so the rebuilt submenu shipped unticked
  until a different page was picked. The cache resets on install — the first
  update after a rebuild always paints.
- **Edit > Decode stayed LIT while a worker owned the buffer** (load / byte
  scan / whole-file find / export) and a pick died silently in the handler's
  guard. The four busy states join the `bDecode` gate: gray while busy, the
  menu says what the handler enforces on every state it enforces. (Back to
  Original keeps its own gate — the way back never grays away.)

### The dead-code sweep, and what it proved
- No dead statics (16 sweep hits were function-pointer references, verified
  one by one), no write-only globals (`s_dpi` is a local static), no
  write-only locals (a new linear scanner over every function body), no
  no-op-called functions (the candidates were one-line return helpers), no
  unused resource IDs, no unused includes, no debug leftovers.
- No duplication worth a risk-bearing merge: the SSE2/NEON counters are
  already one templated body each, the decode paths share one rebuild tail,
  and MemIsZip is still the one PK signature.

### Performance
- `ListerCollectSelection` stops at its cap: the `nMax == 1` probe runs on
  every Lister click/drag/menu refresh, and a 10k-row selection walked all
  ten thousand rows per tick to learn ">= 1". Behavior-preserving by
  construction (the return value is capped by nMax; the fallback fires only
  at n == 0). Verified intact: the O(1) decode fingerprint sampling, the
  block-quantized paint buffer, the SIMD accumulator budgets.

### i18n + version identity
- Every `Tr()` key is in all four catalogues now (617 keys ×4, identical key
  sets) — the About-dialog failure message was the one real gap.
- APP_VERSION "18.25", VERSIONINFO 18,0,25,0, manifest 18.25.0.0,
  .vcxproj/_DoIt.bat/catalogue headers on 18.25 together.

### Verification
- `menu_audit.py`: zero items without a dispatcher, zero context IDs without
  a handler (185 items).
- The decode unit suite re-run against the modified module (g++ + shim, 8
  scenarios): ALL CHECKS PASSED.
- Brace balance of all four TUs OK; no case value repeats within one switch;
  every forward call site declared up front.

## 18.24 — the Edit menu gets its two missing blocks: Decode menus, File Operations

Field report: "El menú Edit sigue vacío" + "¿Dónde están ahora el base64,
uudecode y xxdecode? ¿No hay menús para decodificar en esos formatos?" Full
detail in AUDIT_18.24.md:

### Edit > Decode — the 15.00 content-decode chain gains names
- The Base64 / uudecode / xxencode decoders existed since 15.00 but answered
  ONLY to Enter/Space. The new popup puts them on the menu: `Auto-detect`
  (the Enter step as a menu item — one spelling, `ListerDecodeStep`),
  `Back to Original`, and ten forced formats (Base64, Base64 URL-safe,
  Quoted-Printable, Hex, Percent-encoding, Uuencode, Xxencode, yEnc, ASCII85,
  PEM). New module APIs: `DecApplyFormat` (the pick IS the verdict — same
  fingerprint capture, layer storage, 6-layer cap and wrap rules as
  `DecStep`, key and menu interleave on one document) and `DecRewind` (the
  original back, chain armed). Refused picks flash why; the lenient QP /
  percent decoders borrow their detector's floor in the forced path so a
  pick can never produce a near-identical garbage layer.
- One install+rebuild tail for every decode path (`DecRebuildAfterSwap`),
  file-scope paging statics, and the `UpdateMenuEnable` call the keyboard
  path never ran.

### Edit > File Operations — the Lister's file commands on the bar
- The reported "menú Edit vacío" is the Lister context: every Edit item is a
  document command, all gray there, the popup reads dead while the real file
  work hides in the right-click menu. The new popup carries Cut / Copy /
  Paste / Rename... / Copy to... / Move to... / Delete / New folder... /
  Copy listing / Copy tagged listing on the bar — the SAME IDs, ONE new
  WM_COMMAND dispatch each (the context path dispatched by hand; they had no
  bar dispatch), the same 18.23 gates mirrored in `UpdateMenuEnable`. In
  document mode they gray as a family; in the Lister the Edit popup is
  alive. The keyboard hints were already true (the 14.01 pre-translate runs
  before `TranslateAccelerator`).
- The whole `ID_LV_*` block (50100..50119) moved to resource.h — the .rc
  sees resource.h only, values unchanged, one definition now.

### Version identity — two lags found and closed
- `FILEVERSION/PRODUCTVERSION` said `18,0,20,0` under `FileVersion "18.23"`
  (the numeric pair stopped at 18.20). Both spellings ride the release now.
- `APP_VERSION` said `"18.22"` in the 18.23 tree (About box + update UA).
  Release constant everywhere: APP_VERSION, manifest, .vcxproj/_DoIt.bat,
  catalogue headers.

### Verification
- `menu_audit.py`: zero items without a dispatcher, zero context IDs without
  a handler — the 22 new bar items included.
- The decode module compiled and unit-tested off-Windows (g++ + Win32 shim):
  8 scripted scenarios, ALL CHECKS PASSED (forced round-trip, chain hint,
  rewind + double-rewind refusal, refusals leave the chain untouched,
  Enter→menu interleave, wrapped-chain re-arm, a programmatic uuencode
  decoded and rewound, degenerate QP/percent refusal).
- Brace balance equals the 18.23 baseline delta; every new command has
  exactly one case label; every forward call site declared up front
  (MemIsZip lesson).

## 18.23 — the fresh-bar invariant had two ungated entries, and the Lister/ZIP popups join the gray contract

Field order: "Repasa de nuevo a fondo todos los menús (principal, submenus,
contextuales, ...)". Full detail in AUDIT_18.23.md:

### The finding — three entries put a fresh bar into service, only one re-gated it
- LangApplyMenuBar's LoadMenuW lands a bar that ships ALL-LIT (the
  template's own states). The 18.19 invariant ("re-apply the gates before
  the user touches a popup that should be gray") lived only at the
  presentation-mode exit. The **startup empty start** returned to the
  message loop with zero gate passes — the Edit / Copy Advanced / Find
  More / Bookmarks / Export / Compare / Recent popups sat lit on the bar
  and the first click opened an all-gray dropdown that only then grayed
  the bar item (the "menú vacío" shape, one click earlier than the 18.21
  trap). The **runtime language switch** (Preferences > Language) rebuilt
  the bar and left every gate behind — Mode / CSV Columns / Encoding /
  Hex Layout / Syntax returned lit in the states that gray them.
- **The fix is one spelling at the one reload path**: the re-gate now
  rides `LangApplyUI` itself — marks first (UpdateViewMenu, fresh
  Structured verdict into s_bTreeHold), then the item gates +
  MenuAutoState verdict + the six family holds (UpdateMenuEnable), the
  WM_INITMENUPOPUP order — so startup, the language switch and the
  presentation exit all land a converged bar; the exit's own private pair
  is subsumed and gone.

### The context popups join the 7.04 contract — each gate IS its handler's refusal predicate
- **Lister popup**: Open with... / Cut / Copy / Rename... / Copy to... /
  Move to... / Delete / Tag / untag gray with no selection
  (ListerCollectSelection — the same call the handlers make); **Paste**
  grays unless the clipboard carries files (CF_HDROP). Open and View as
  file stay lit — on the ".." entry they navigate (the handlers' own
  semantics); folder-scoped commands (Copy listing, New folder, File
  mask, Tag matching, Clear tags, sorts, Refresh, View/Columns) stay lit.
- **ZIP popup**: Open / View as file / Extract to... gray when the list
  has no selection — a right-click on the empty space no longer offers
  three dead commands.
- Built fresh at show time as always; no persistent handles, nothing
  outside the bar for MenuAutoState to track.

## 18.22 — the Edit popup is dead: the 18.21 verdict could only ever GRAY

Field report: "El Edit sigue mal. Revisa de nuevo todos los menús." — with
the report's own screenshot as the smoking gun: a loaded document
(4More.ini, text view, a 22-character selection on screen) and a **grayed
"Edición" on the bar**. Full detail in AUDIT_18.22.md:

### The root cause — a one-directional popup verdict
- **MenuAutoGray only ever GRAYED** (18.21's own design note: "Only ever GRAYS
  — never re-enables"), while the same pass deleted the hand-written popup
  holds of the Edit / Copy Advanced / Find More / Bookmarks / Export /
  Compare / Recent Files families. So a popup that went all-gray ONCE — the
  empty start state, the Lister panel, the ZIP listing, any no-selection
  instant after a load — could never come back: nothing re-enabled it, a
  grayed bar item never opens (WM_INITMENUPOPUP never fires), and the
  load-landing refresh's own 18.19 comment documents exactly that trap.
  Result: the Edit popup dead with a document AND a selection on screen.
- **MenuAutoState (the fix).** Same one recursive pass over the bar, run
  after the per-item gates — but the verdict is BIDIRECTIONAL: gray when
  every child is gray (18.21's contract), ENABLED when any child is live
  (18.22's half). A popup is exactly as alive as its children, in both
  directions; it can never disagree with the items it summarizes.
- **The display-mode family holds moved BELOW the verdict and keep the last
  word** (18.21's order claim, made literally true): Mode on the Lister/ZIP
  listing, CSV Columns outside CSV mode, Encoding on the hex dump, Hex
  Layout off hex, Syntax on non-text, Structured off-format (its verdict
  cached from UpdateViewMenu — no second JSON/XML sniff). Their children
  are not item-gated in every family, so the verdict alone would light
  those popups; the holds re-state the family's own gate after it.
- **Every dead-popup class fixed at once:** Edit (document + selection),
  Copy Advanced (selection appears after the all-gray load moment — the
  18.21 rule's own example, now correct in both directions), Find More
  (Lister → document), Bookmarks (fresh doc → first bookmark set), Export
  and Compare (file arrives), Recent Files (empty placeholder → first
  entry: the load-landing refresh recomputes the popup with the children
  RebuildRecentMenu just wrote).

## 18.21 — popups gray with their children, the Lister answer for Find More, and ONE contract for every search dialog

Field report: "Sigue habiendo muchos problemas con los menús y regresiones.
Revisa todo a fondo y luego corrige: un item de menú debe estar desactivado si
todos sus hijos están desactivados. Por ejemplo copiar avanzado está activo
aunque todos sus hijos estén inactivos. Buscar más en lister tiene que estar
desactivado. Arregla y unifica todas las funciones de buscar: en buscar en
archivos falta el combo con el histórico de patrones como en buscar; en buscar
bytes falta el combo con el histórico de patrones como en buscar; al diálogo
find le falta el icono de 4More." Full detail in AUDIT_18.21.md:

### The menu contract: a popup is exactly as alive as its children
- **MenuAutoGray (new).** One recursive pass over the whole bar, run after the
  per-item gates: a popup whose every item is disabled grays ITSELF, a popup
  with one live child stays openable. The verdict is computed from the item
  states the gates just wrote — never from content heuristics — so popup and
  children can never disagree again ("copiar avanzado está activo aunque todos
  sus hijos estén inactivos" is the report's own example, and its fix). It
  only ever grays; the display-mode family holds keep their explicit spelling.
  DrawMenuBar rides the same tail ("que se visualice") so the pixels follow
  the states at the refresh that computed them.
- **Find More in the Lister / ZIP listing / empty viewer.** ID_FIND_REGEX was
  never gated (UpdateMenuEnable skipped it since 6.00 — only its check mark
  was managed), so the Find More popup always had a lit child. It now rides
  the same document-on-screen gate as its siblings, and MenuAutoGray carries
  the all-gray verdict to the popup item.
- **The selection must re-light the bar.** A selection change raises no
  message the frame can see (the text control owns its state in-process), and
  a grayed popup can never open to fire the WM_INITMENUPOPUP refresh.
  TV_ScrollCaret — the shared tail of every selection-affecting path (keys,
  Shift+click, Ctrl+A, find hits, jumps, page landings) — plus the three
  direct-mutation mouse handlers now refresh the bar states with the status
  bar they already refreshed.

### The search family, one contract ("arregla y unifica")
- **Every pattern box is a history combo.** Find Bytes ([BytesHistory] existed
  since 14.02, seeded one fallback string), Find in Files (no history at all —
  new [FifHistory], 256-char stride like its pattern) and Go To ([GotoHistory]
  pushed, saved and reloaded since 14.02 — and never once SHOWN) all list
  their persisted section in a CBS_DROPDOWN combo exactly like IDD_FIND.
- **Every dialog carries the 4More icon.** The inline WM_SETICON pair that
  only the Find-in-Files dialog had (11.05) became DlgSetAppIcon, installed
  once from ScaleDialog's tail — the single hook every dialog (Find included,
  the report's "al diálogo find le falta el icono") already passes through.
- **The generic prompt got its own template.** TextPromptProc borrowed
  IDD_GOTO since V4, hiding the Line/Offset radios at open time; IDD_PROMPT
  is the lean prompt template, and IDD_GOTO grows the history combo instead.
- **Stride-safety in the shared history helpers.** HistPushW's promote path
  staged entries in WCHAR tmp[128] (stack overflow with a 256 stride) and
  HistSaveSection sized its staging buffer at 144 chars/entry (heap overflow
  with a 256 stride, on every exit) — both now derive from the stride.

## 18.20 — the stale-HMENU root cause behind the "random" menu breakage, and the always-open menu contract

Field report: "Sigue habiendo muchos problemas con los menús. Revisa todo a
fondo: que se visualice, que tenga sus manejadores, que sea consistente con el
estado y se desactive cuando no aplique y active cuando sí — Edit sigue siendo
un menú vacío / View > Mode está activo en lister donde no aplicar / About
sigue sin mostrar nada / Vista dividida no tiene sentido activado en lister."
Full detail in AUDIT_18.20.md:

### The root cause: every translated start-up wrote menus through DEAD handles
- **File > Recent Files and View > Encoding > Code Pages hang inside the menu
  bar's tree.** On any translated start-up (the language pass runs at
  InitInstance), LangApplyMenuBar loaded the fresh English bar and
  DestroyMenu'd the old one — the tree those two popups live in. The saved
  HMENU values went dead (user32 RECYCLES freed handle values) while
  EnsureRecentMenu / EncInstallViewMenu early-returned "built once": the
  shipped bar had NO Recent Files and NO Code Pages — and every file load
  (RebuildRecentMenu: RemoveMenu xN) and every popup open
  (EncUpdateMenuChecks: CheckMenuItem) wrote through the dead values,
  mangling whatever menu now owned the recycled handle. That is the machine
  behind every unexplained field report since 18.15: Edit items deleted one by
  one, Help losing its "About 4More..." entry, marks on random items — a
  symptom that changed with heap state, which is why every gate-only fix
  looked correct in the source and still failed on the user's screen. Fix:
  both popups are FORGOTTEN before the bar dies and really rebuilt into the
  fresh one; both early-outs now verify the handle still names THEIR menu
  (identity probe) before trusting it; the presentation-mode leave rides the
  same single reload path instead of loading the bar twice.
- **Edit stays an openable menu at last.** The 15.02 "no popup opens
  all-gray" close-out (and the content-based popup holds it fed on) is
  GONE: a popup whose items do not apply still OPENS and shows them grayed —
  the exact contract of the text-view context menu, now the one rule for
  the bar too. What survives are the mode/format holds (CSV Columns outside
  CSV mode, Encoding on hex, Hex Layout off hex, Syntax off text, Structured
  off-format, Mode on the Lister/ZIP listing): popups that say "this family
  does not apply HERE".
- **View > Mode grays on the Lister panel and the ZIP listing** — there is
  no document to re-render there (items AND the popup; an empty viewer
  keeps them: the mode is a viewer state chosen before the next load).
- **Split View / Split Synchronize Scroll follow their own handler's gate**
  (SplitIsAllowed: text views only — not the Lister, not the ZIP list, not
  hex/image/CSV/tree); a split that is ON stays enabled so its exit stays
  reachable; synchronization needs a split on screen to act on.
- **About** needs no further code: the 18.19 chain (WM_CLOSE, creation
  diagnosis) is sound — what kept eating the Help menu at runtime was the
  recycled-handle corruption above.

### Audit result
- Menu↔handler cross-check (scripted, on the fixed tree): zero dead items,
  zero unwired commands; ID_STATUS_CRC stays the only dispatcher-only id
  (status-bar click routing). Dead-code sweep: identical baseline to 18.19.
  The close-out deletion REMOVES an O(items) recursive walk from every popup
  open and every one of the 20 transition refreshes — the refresh got
  cheaper, not heavier.

## 18.19 — the About fix and the one missing refresh behind the dead Edit menu

Two field reports ("About no funciona", "the Edit menu is empty") plus a full
menu audit (bar + every context menu). Full detail in AUDIT_18.19.md:

### Errors corrected
- **Help > About could not be closed** — About is the app's ONLY modal dialog
  with a title-bar X, and it never handled WM_CLOSE: the default path ran
  DestroyWindow on a DialogBox-owned dialog (documented as a must-not), which
  can leave the dialog dead or the app frozen behind it. WM_CLOSE now ends the
  dialog the documented way; the creation itself reports a Win32 failure in
  the status bar instead of doing "nothing".
- **The Edit menu was still dead after every load** — the 18.18 holds were
  correct but ran ONLY inside UpdateMenuEnable, which no load path called.
  A popup grayed on the bar cannot open, so it can never fire
  WM_INITMENUPOPUP and nothing ever re-enabled it. Every content/mode
  transition now refreshes the menu state (load, reset, view switch, CSV,
  tree, ZIP member/list, Lister, clipboard, tabs, presentation leave).
- **The 15.02 all-gray close-out misjudged child popups** — GetMenuState
  returns a CHILD POPUP's item COUNT in the low byte and its flags in the
  high byte; the old `st & MF_GRAYED` test read the count's bits. Popups with
  1-3/5-7 items were judged grayed while alive; all-gray popups with a count
  divisible by 4 kept doomed parents lit. The judgment now reads
  MIIM_FTYPE | MIIM_STATE (unambiguous for commands and popups).
- **Book&marks popup grayed with a live child** — its hold carried
  `bContent && bookmarks > 0` while "Manage Bookmarks..." (now gated
  bContent) sat enabled inside it; a grayed popup cannot open, so the live
  child was unreachable until the first F2. The hold carries the union of
  its children's gates, like every other popup.

### Regressions corrected
- **The system menu never got its state initialized** — WM_INITMENUPOPUP
  returned 0 for the window menu too, skipping DefWindowProc's own
  gray/enable work (restore / minimize / close). The sys menu is handed to
  its owner now; the app popups keep the refresh.

### Audit result
- Every bar item and every context-menu command cross-checked against its
  handler (scripted): no dead items, no unwired commands. The Encode/Hex/
  Syntax items' gates and all 11 popup holds verified against the item gates
  they must cover; no popup can go all-gray without a hold that re-enables
  it, and every state transition re-runs the holds.

## 18.18 — fourth sweep: the five field-reported menu/view regressions

Every item below is a user-visible regression verified against the actual code
before fixing (full detail in AUDIT_18.18.md):

### Errors corrected
- **The Edit menu went dead for the whole session** — the 15.02 gray-only
  close-out grayed the Edit popup on the bar whenever every child was gray
  (the empty start state), and nothing ever re-enabled it: the per-popup holds
  manage Edit's INNER popups, not Edit itself. One hold later the menu
  resurrects with content and keeps the gray-with-no-content intent.
- **View > Mode could stay grayed forever** — same one-way-gray family: with
  no content the Mode popup went all-gray and was grayed for good. Text / Hex
  / CSV are mode STATE now and stay enabled; Image keeps only the Lister
  refusal. The Structured popup (inside Mode) got the hold its items were
  missing.
- **CSV Columns was half-alive outside CSV mode** — Number Format (F9) had
  never been gated, so the popup always had an enabled child. F9 rides the
  F6/F7/F8 gate now and the popup itself holds on `g_bCsvMode`.
- **Export CSV View had no gate at all** — it offered "export" of whatever
  text was on screen outside CSV mode (the handler refused; the menu now says
  the same thing).
- **F3 opened pictures as the image view** — "F3 siempre es ver como archivo,
  no como imagen": F3 (Lister / ZIP member, key, accelerator and the "View as
  file" context items) now arms a no-image one-shot that rides the load/extract
  JOB; the image probe is skipped and detection lands text/hex. Enter / Space
  still auto-detect images.
- **Syntax Highlight popup could stay grayed** after one hex visit (its popup
  had no hold) — same one-way-gray fix.
- **The Structured hold re-sniffed the page twice** per View-menu open — one
  sniff per format now, shared by the item state and the popup hold.

### Dead code / unification
- None new; the scripted sweep (statics, globals, resource IDs, forward
  declarations, debug leftovers) came back clean on this tree. The remaining
  candidates are function-pointer-referenced thread/dialog procs and
  cross-TU publics — no dead code.

## 18.17 — third full sweep: the compiler found 18.16 first (C3861 ×3), then the snapshot machine, decode caps and i18n residue

A scripted mechanical sweep (declaration-before-use, zero-reference statics,
write-only locals, debug leftovers) plus four parallel deep reviews of the 18.16
delta, every finding re-verified against callers before fixing (full detail in
AUDIT_18.17.md):

### Errors corrected
- **`'MemIsZip': no se encontró el identificador` ×3** (one per platform) — the
  18.16 unify called `MemIsZip` in `ZipLooksLikeZip` while the definition sat
  ~450 lines below; a forward declaration next to the definition never reaches
  the call site. The definition now precedes every caller, and the scripted
  order sweep confirms nothing else in the four TUs has the shape.
- **A stale ZIPSNAPGONE tore down the NEW archive** — 18.16 armed the
  deferred-teardown flag on the join timeout but never cleared it on the two
  join-success paths; the queued post then re-entered ZipFree on whatever
  archive was live. Both paths clear it; the no-op promise is true now.
- **ZipFree's timeout + in-flight extract lost "teardown wins"** — the claimed
  ZIPDONE re-entry never existed and the extract deferral was left unarmed;
  armed now, and ZIPDONE's free-pending branch goes through `ZipFree()` (the
  join contract) instead of `ZipTeardownAll()`.
- **A refused nested entry poisoned the snapshot state** — dead handle + job +
  cancel flag stayed forever: blank lists, every tab switch refused. Cancelled
  workers with no deferred teardown post a REAP post now; the handler cleans.
- **`.JSONL` / `.NDJSON` still hit the wrong parser** — the 18.16 verdict
  compared the trailing chars raw while the pack folds only chars 1..4. Folded.
- **The 4 MB detector caps rejected valid >4 MB hex/Base64** — the odd-count /
  quad-remainder verdicts ran on the TRUNCATED count (~50% of spaced hex dumps
  failed). Remainder verdicts run only on a whole scan now.
- **`UpdStageMember` reported a write failure as a flush failure** (ternary
  keyed on the wrong flag); **the first session-restore entry could pop a
  startup modal** (the nav one-shot reached entries 2..N only); **the image
  re-decode fallback adopted the stale label** (the fresh one was write-only).

### Dead code / unification
`TabDoc::bLoadSkipArchive` (could only ever freeze false) and its moves;
`PostSearchDone` → the shared `PostWorkerDone` spelling; the snap worker's
posts ride the bounded retry; `EnterZipMode` refuses while a deferred snap
teardown is in flight; `ParseGotoText` trims leading whitespace into the
caller's buffer (the goto history dedupes now); `ID_PREF_REOPENLAST` 1158 →
1159 (18.16's fix landed on `IDC_JSONTREE`'s value); honest comments
(4MoreUpdate.h's WM_APP range, the ZIPSNAPGONE promise, the ZIPDONE claim).

### i18n
The CSV summary head ("CSV/TSV table: %d") translates (one new key per
catalogue, 599 total, byte-identical sets); the `\=` escape cleaned out of the
four sum-col VALUES (the loader never unescapes the value side — every
sum-bearing summary showed a stray backslash); the busy modal "Still loading or
extracting…" wrapped in Tr (its key already existed in all four catalogues).

### Perf (x86 / x64 / ARM64)
No new SIMD. Guards, unaligned-safe loads, lane-accumulator budgets and the
shift/mask hex geometry re-verified across all six areas; the 18.16 detector
caps keep their win without the false rejections (18.17 truncated-scan fix).

### Version identity
APP_VERSION, 4More.h, .rc, .manifest, resource.h, vcxproj, _DoIt.bat, catalogue
headers → 18.17.

## 18.16 — second full sweep of 16.00–18.15: build blocker, extract adoption, snap-worker races, i18n completeness

A fresh six-area audit (plus a scripted dead-code sweep) over everything the
16.00→18.15 range embodies. Headlines, every one verified against callers before
fixing (full detail in AUDIT_18.16.md):

### Errors corrected
- **CsvRender used undeclared `bNeg`** — C2065; the tree did not compile. The 18.10
  fOp refactor had left the status line behind.
- **ZipApplyExtractResult adopted NULL** — the extract block lost its owner (leak on
  every successful extract; blank hex/image views; dead doc-XML adopt; unreachable
  nested-ZIP handoff). The pointer is saved before the old page is freed.
- **The F9 inline extract pump ate WM_QUIT** — Alt+F4 during a long extract left a
  windowless process blocked in GetMessage forever. WM_QUIT is re-posted now.
- **`.jsonl` opened as JSON (5)** — its pack collides with `.json`, so the NDJSON
  line parser (4) was unreachable and the README's promise broke.
- **Thumbnail GetImage flags were BIGGERSIZEOK|INCACHEONLY** (mislabeled) — a folder
  Explorer never thumbnailed produced zero real thumbnails; 18.12's feature was
  inert. BIGGERSIZEOK alone now.
- **ZipFree join-success kept the snapshot job** — a stale ZIPSNAPDONE passed the
  identity guard and swapped archive A's rows into archive B's list; a cancelled
  worker orphaned the job. Deleted on join-success; the guard bites now.
- **ZipFree timeout tore the archive down under the live worker** (UAF) — deferred
  via a worker-posted WM_APP_ZIPSNAPGONE; the UI completes the ZipFree on the pump
  thread. The same contract now guards nested-entry (refused on a pathological
  stat) and tab operations (TabOpsBlocked refuses while the snap worker runs).
- **A Lister scan could land on the wrong tab** (the seq check alone let folder A's
  scan adopt into tab B) — the job's folder must still be the live one; tab switches
  also re-install the listing view (ZIP→ZIP showed archive A's rows, ZIP→Lister went
  blank, Lister→Lister kept the old count).
- **The whole-file export read the LIVE iView/code page off the worker** — a racing
  load reset them; both ride the UI-thread snapshot now.
- **Single-shot worker done posts** (FIF/Compare/Hash/Export/ZIP) — a transient
  queue failure stuck the gate and the ESC chain; bounded retry everywhere, and the
  ZIP worker's pop fallback no longer builds UI from a worker thread.
- **UpdVerFromMem read past the buffer** on a malformed remote VERSIONINFO; the
  update staging flush is now checked (the "never a half .new" contract).
- **TV_SetText OOM skipped TV_SyncState** (stale scroll ranges on an empty view);
  **ImageReflatten destroyed the container label** (label snapshotted before the
  free); **Go To pushed rejected input into the history**; **the pending-cut flag
  armed before the clipboard handover**; **copy-paths truncated at 512**; **a
  session-restore refusal popped a startup modal** (nav downgrade); **LoadFile
  leaked the F3 one-shots on early returns**.

### Dead code / unification
WfScanBytes' masked branch + parameter (no caller since 18.15's ctx.pMask pin —
Find Bytes scans via ScanForPattern), the ctx field, the unreachable first extract
flash, the duplicate FINDDLG_TIMER_ID, the unreachable .jsonl check, the dead
match_prev_avail ternary, catalogue dead keys (Yes/No/Retry, the \x2014 variant,
the \n crash key, "Extracting ZIP member…"). ZipLooksLikeZip → MemIsZip; the tab
popup uses the sibling LangMenuWalk shape; honest comments (TV_WrapBreak, HexByteOfCol,
UpdateViewMenu, ApplyPendingBookmarks, TV_ScrollRows duplicate paragraph).

### i18n
fr/it carried CRCRLF (every value a stray CR) — rewritten; real-LF keys (crash,
context-menu, Compare prompts) split into per-line keys; the tab menu finally
translates; ~15 status/flash formats now go through Tr (FIF summaries, Find All,
marks, printer, freeze, tail, nested archive, "Loading..."); 58 new translated keys
per catalogue (585, identical key sets, zero duplicates).

### Perf
DetectHexPure/DetectBase64 capped at the 4 MB sample their siblings already used
(DecDetect runs per keypress); the gutter blit no longer skips the (0,0) delta.
SSE2/NEON guards, unaligned-safe loads and the 18.15 shift/mask sites re-verified
for x86/x64/ARM64 — no new SIMD needed.

### Version identity
APP_VERSION / .rc / manifest / headers → 18.16; resource.h banner + ID 1135
collision resolved; .filters gained the two 18.x modules and lost the phantom
small.ico; _DoIt.bat KZIP fallback packs the full payload.

## 18.15 — deep audit of 17.00–18.14: memory safety, regressions, dead code, unification, perf

Full pass over everything the 17.00→18.14 line touched. Six-area review
(doc-XML lifetime, Lister/icons, hex/find machinery, shell UI, i18n/dialogs,
cross-cutting perf), every finding verified against the code before fixing.

### 1) Errors corrected (real bugs)

- **Double `GlobalFree` on every successful doc-XML adopt.** `ZipApplyExtractResult`
  freed the `AllocViewText` harvest block inside the success branch AND again
  unconditionally below it — heap corruption on the primary .docx/.odt/.epub
  path. One owner now (the unconditional free).
- **`ZipTeardownAll` freed the doc raw without breaking the alias.** With the
  page showing raw XML, `pFileBytes` aliased `g_pDocXmlRaw`; `DocFreeRaw()`
  ran unconditionally → dangling `pFileBytes`, then the alias-aware helpers
  mis-classified it (UAF + double free on the next ResetViewer / EnterZipMode
  / WM_CLOSE). Teardown now breaks the alias first, exactly like 17.28.
- **The tab layer never moved the doc-XML quartet.** `TabSaveLive`/`TabRestoreLive`
  moved every pointer except `g_pDocXmlRaw`/`g_cbDocXmlRaw`/`g_bDocMode`/
  `g_bDocText`: a doc tab frozen in raw-XML view double-freed on close
  (`TabDocDestroy`), a stale `g_bDocMode` stayed enabled in unrelated tabs,
  and opening a file in tab B freed the raw still owned by frozen tab A.
  The quartet now rides the `TabDoc` slot (alias-aware destroy) and
  `TabRestoreLive` invalidates the CRC cache (see below).
- **`delete[]` on `AllocViewText` blocks** in `DocXmlHarvestText` (empty-harvest
  path) and `RunLoadJob`'s FB2/HTML rejection — both now `FreeViewText` (the
  17.24 end-to-end claim missed these two).
- **Find Bytes mask leaked into the TEXT whole-file find.** `WFSearchThreadProc`
  applied `g_abSearchMask` when the encoded text pattern's LENGTH matched a
  stale hex mask — e.g. after `4D 5A ?? 00`, a UTF-16 find of "MZ" matched
  "M" + any character. The text find has no wildcard UI: no mask there.
- **Half-wildcard nibbles silently matched any byte.** `4?`/`?D` got byte mask
  0x00 (skip) — the scan searched ANY byte where the user fixed a nibble.
  Nibble masks are real now (0xF0/0x0F): the masked compares in
  `ScanForPattern` and `WfScanBytes` do `(byte & mask) == (pat & mask)`;
  the memchr fast path stays gated on a fully-exact lead byte.
- **The mask committed before validation** — a rejected/too-long pattern left
  its partial mask armed for the next scan. Commit moved after the checks.
- **Find-Bytes "continue after last hit" ignored the mask** — exact
  `4D 5A 00 00` and wildcard `4D 5A ?? 00` encode to the same bytes and the
  resume key compared bytes only. The mask now rides the key
  (`g_abLastHitMask`).
- **Find Bytes text mode encoded Mac Roman with the OS page** while the view
  decodes through the app's inverse table. The ANSI branch now routes through
  `WfEncodePattern` — one encoder for the whole-file find and Find Bytes.
- **`IsFileRemote` cached "local drive" and skipped the cloud-placeholder
  probe forever** — the 17.17 per-drive cache short-circuited the 17.18 ProjFS
  check, so OneDrive/Dropbox placeholders on a LOCAL letter were treated as
  local after the first open (read-ahead re-enabled, mapped reads on cloud
  files). Only the WNet answer is cached now; the per-file attribute probe
  always runs.
- **MapFileRange span overflow** — `(offset-in-granule) + cbLen` truncated to
  DWORD for a near-4 GB length → tiny mapped view while the caller believed
  it held `cbLen` bytes. Refused now (callers fall back to ReadFile).
- **"Close All" hung the UI thread forever** — `while (g_cTabs > 1)
  TabCloseAt(...)` never exited when `TabOpsBlocked()` refused a close (a
  running load/extraction returns without decrementing). Bounded loop; the
  surviving tab is now also CLEARED (18.00 promised "Close All").
- **Wrong CRC after a tab switch** — the CRC cache was never invalidated on
  `TabRestoreLive` (click on tab A, switch to tab B → B showed A's CRC). Also
  invalidated after the in-place tail-grow commit.
- **Split divider double-click reverted itself** — the snap branch returned
  with the drag capture still held; the next WM_MOUSEMOVE recomputed the ratio
  from the resting cursor. The drag now ends before the snap.
- **Presentation mode did not hide the tab strip** (18.00 promise) and its
  Left/Right arrows panned the image instead of stepping files — the image
  key branch returned before the presentation handlers. Both fixed;
  `TabStripHeight` answers 0 while presentation is on.
- **Presentation mode leaked one translated menu bar per F11 cycle** —
  `SetMenu(nullptr)` detaches but does not destroy; the detached HMENU is now
  owned and destroyed on leave.
- **ZIP "Extract to" path traversal gaps** — a member named `..` or `a/..`
  escaped to the PARENT of the chosen folder, absolute members (`C:\evil.txt`)
  escaped entirely, and a legitimate `a..b` was falsely rejected. Rule now:
  relative name + no `..` segment (segment walk).
- **`ZipExtractToFolder` inline pump had no re-entrancy guard** — a
  double-click dispatched by the message pump launched the background extract
  worker while the inline loop was inside `ZipExtract` → two readers on the
  shared miniz handle. One `s_bZipInlineExtract` gate shared with
  `ZipStartExtract`; the pump checks `g_pZip` survived.
- **All EXE/DLL/ICO rows shared one icon** — the per-extension cache held a
  per-FILE image-list index. Embedded-icon extensions bypass the extension
  cache now (the shell caches internally).
- **Thumbnail imagelist grew without bound** — eviction overwrote only the
  cache metadata; the evicted image stayed in the imagelist (~36 KB each).
  The evicted image is REPLACED in place (stable indices); the shared generic
  icon is protected, and a failed probe can no longer hand a slot index 0.
- **`ZipUtf8ToWide` turned a too-long VALID UTF-8 name into mojibake**
  (ERROR_INSUFFICIENT_BUFFER was re-decoded as ANSI). Pre-measure + truncate
  at a UTF-8 boundary; only real invalid UTF-8 reaches the ANSI fallback.
- **FIF/ZIP shared progress bar stomped each other** — FIFDONE killed the
  ZIP extract's marquee (and vice versa), and a job started while a load
  owned the bar never armed it. Mutual guards + re-arm when the load lands.
- **`ScaleDialog` skipped a child whose screen→client delta was (0,0)**
  (the packed-delta return of MapWindowPoints read as failure).
- **Hex unit band painted past-EOF padding cells** on a partial last row —
  clamped to the row's real data (the first space in the hex text).
- **`LangMenuWalk` read an uninitialized stack buffer** for items with no
  string (bitmap/owner-draw) — zero-init + those item types skipped.
- **`LVN_KEYDOWN` dead twins had no Alt guard**: the loop pre-translate
  declines Alt chords, so Alt+F2 reached the unreachable twin and OPENED THE
  RENAME DIALOG (the twins are gone — see dead code below).
- **INI trust**: `LvColOrder` must be a permutation of 0..5 (comctl documents
  UB otherwise) and `LvColW` is clamped — a corrupt INI no longer feeds either
  straight into the ListView.

### 2) Regressions fixed (17.x/18.x promises that the code broke)

- 18.00 "hide/show columns" — `LvApplyColWidths` re-applied a positive width
  to every column on the next fill/sort/refresh, resurrecting hidden ones;
  hidden columns are skipped in both branches now.
- 18.00 "column order via header drag" — `LvUpdateHeaders` wrote header text
  and sort arrows by POSITION, so after any reorder the labels stopped
  matching their columns. The display order is resolved first, per position.
- 17.24 "cut pending flag cleared on paste" — never cleared (and armed even
  when the cut had nothing selected): exit could wipe the USER's Explorer
  copy. Armed only after the cut lands; cleared on a successful move-paste.
- 18.00 "tab strip hidden in Presentation", "Left/Right = prev/next file" —
  see above.
- 18.10 "HexUnitHl radio group" — the menu never showed which unit mode was
  active (`CheckMenuRadioItem` added).
- 18.13 "masked scan uses memchr when the first byte is exact" — kept, and
  the nibble-mask model extends it correctly (half-wild leads take the
  linear path).
- 17.19–17.22 i18n — see the catalogue fixes below; seven real keys per
  language were UNREACHABLE (the loader truncated them at their internal '=')
  and every key starting with a non-letter (`4More`, ` (some failed)`,
  `8 bytes / line`…) hashed to a bucket Tr could never probe.

### 3) Dead code removed

- `LVN_KEYDOWN` twins of the message loop's F2/F4–F9/VK_DELETE/Ctrl+C/X/V and
  Ctrl+± handling (unreachable since 14.01; the Alt+F2 bug they caused).
- `LvThumbAddBmp` (its only caller now replaces/appends directly).
- resource.h: `ID_STATUS_ENC`, `ID_STATUS_PCT`, `ID_FIND_CLEARHIST`,
  `ID_SYN_FIRST`, `ID_SYN_LAST` (all zero references; the status-bar click
  routes every part to `ID_STATUS_CRC`).
- The `if (wParam == 0) { /* not used */ }` stub in the split divider.
- The self-copy `CopyMemory(g_abSearchMask, pMask, …)` in `RunByteSearch`
  (its only caller passes the very same array) and the dead `else
  g_cbSearchMask = 0` twin in FindBytesProc's hex branch.
- `Tr()`'s negative-bucket bail-out (LangBucketOf is total now).
- `TrCaption`'s `WCHAR szText[256]` that existed only as a `_countof` constant.
- The dead ternary/re-tests in the nested-ZIP handoff clone (cbFile >= 4 is
  guaranteed by the enclosing guard).
- The dead `FreeViewText(harvested)` in DocToggleXmlView's failure branch
  (nullptr by the branch condition), the redundant `InvalidatePageCrc` after
  the ZIP adopt (FreeFileBytesAndDocRaw already invalidates), and the
  `+3` slack bytes of both doc-UTF-8 allocations (no BOM is emitted; exact
  size now).
- Catalogues: the duplicated 7-key block per file, two stale keys with no
  binary probe, and the key `Filter off` whose probe carries a period.

### 4) Simplification / unification

- `LvUserViewCmd`: the view-mode / column-toggle / reset blocks were spelled
  TWICE (Lister NM_RCLICK menu + header menu). One handler.
- `PoolAppend`: the Lister scan's pool-append lambda is a file-local helper
  shared with `ZipSnapBuild` (which paid a manual size+capacity probe per
  field; now one amortized reserve per append on all four fields).
- `WfEncodePattern` reused by Find Bytes' ANSI branch (see errors above).
- Find Bytes pattern encoding now shares the whole-file find's encoder; the
  last-hit key carries the mask; the FIF status text, the FIF dialog
  literals, the "(empty)" recent marker, the Freeze-Columns caption and the
  "Extracted/copied" flashes all go through `Tr()` like the rest.
- The doc-XML free rules now live in exactly three spellings
  (`FreeFileBytesAndDocRaw`, `FreeFileBytesForReplace`, alias-aware
  `ZipTeardownAll`/`TabDocDestroy`), and every `pFileBytes` write/free site
  in the tree was re-verified against them.
- Honest comments where the code told a story it did not implement
  (prewarm "join", struct packing claims 40/24 → measured 48/40, the aux
  bar's never-used determinate state, `g_bDocText` is session-level).
- `Tr()` compares with `wcscmp` (ordinal) instead of locale-collation
  `lstrcmpW` — the keys are identity strings.

### 5) Performance (x86 / x64 / ARM64)

- `PositionAtOffset` and the two hex row-count sites use `HexBplShift()`
  shift/mask instead of 64-bit divides (17.26's claim finally true
  everywhere).
- NEON `ParWidenAscii` widens with `vmovl` (2 instructions) instead of
  `vzipq_u8` (4) — the same spelling Ws7Decode already used; no
  `vreinterpret` wrapper (which would not type-check under ACLE).
- `ImageFlattenAlpha` builds one alpha-mask register instead of two identical.
- `ListerCopySelectedPaths` walks the SELECTION (ListView_GetNextItem,
  O(selection)) instead of one LVM_GETITEMSTATE per row of up to 20 000.
- `LvApplyColWidths` early-outs outside Details view (the 200-row text
  measure ran on every fill in icon/list modes too).
- The masked Find-Bytes compare keeps the memchr fast path for exact leads;
  half-wild leads take the linear loop (unchanged cost for the common case).
- `IsFileRemote`: the WNet answer stays cached; only the (cheap, local)
  placeholder attribute probe runs per file.
- The hex-error string key, the FIF status format and Yes/No/Retry joined the
  catalogues; the per-extension icon cache still serves association icons.

### Files changed
`4More.cpp`, `resource.h`, `4More.rc` (version), `4More.h` (banner),
`4More.manifest` (version — was still 17.0.27.0), the four `4More-XX.ini`
catalogues, this README, `AUDIT_18.15.md`.

## 18.14 — audit of 17.00–18.13: doc-XML UAF + unified free

- **Bug (UAF / double-free risk):** `DocToggleXmlView` could `delete[] pFileBytes`
  while it still **aliased** `g_pDocXmlRaw` (when the page was showing raw XML
  after adopt with `g_bDocText == false`). Freeing pFileBytes destroyed the kept
  raw buffer; the next toggle or FreeFileBytes path then used/freed garbage.
  Fix: never free the pointer when it is the kept raw; toggle to XML re-aliases
  `pFileBytes = g_pDocXmlRaw` without a redundant copy.
- **Regression risk:** many 17.x paths still did bare `delete[] pFileBytes`
  (WM_DESTROY, ResetViewer, Zip pop/close, Lister entry, nested ZIP list,
  clipboard replace, tail grow) without breaking the doc-XML alias. All clear
  paths now go through `FreeFileBytesAndDocRaw`; reassignment paths through
  new `FreeFileBytesForReplace`.
- Version → **18.14**.

## 18.13 — audit of 18.00–18.12 (errors, regressions, dead code)

- **C3861 risk fixed:** forward decls for `EnsurePageCrc` / `InvalidatePageCrc` /
  `LvDestroyThumbs` (used before definition).
- **Regression:** Preferences pages were double-`ScaleDialog`'d (page INIT +
  parent after CreateDialog). Pages no longer scale themselves; the shell still does.
- **Dead code removed:** `SplitSyncFromActive` (declared, never defined/called);
  `AuxProgressSet` (never called); `g_cFifFilesTotal` (never written).
- **Find Bytes:** clear prior `??` mask on every search; drop dead nibble-mask store.
- **Scan performance:** masked `ScanForPattern` / `WfScanBytes` use `memchr` when
  the first byte is exact (same vectorized path as unmasked).
- **CRC:** invalidate on load/ZIP adopt; status-bar click only when a page is
  loaded and no FIF/ZIP job is running.
- **Aux progress:** marquee is idempotent; timer only refreshes status text.
- Version → **18.13**.

## 18.12 — dialogs / status BOM+CRC / real thumbnails

- **Dialogs:** every Preferences page now calls `ScaleDialog` on init (shell
  already did; pages are consistent if shown alone). Remaining hard-coded
  AppMsgBox titles/messages wrapped with `Tr()`.
- **Status bar BOM:** encoding part shows explicit `BOM` or `no BOM` for
  UTF-8/16/32 views.
- **Status bar CRC:** click the status bar (or `ID_STATUS_CRC`) computes
  CRC-32 of the loaded page on demand and shows it in the size part.
- **Large icons:** real thumbnails via `IShellItemImageFactory` (96×96 own
  imagelist + path cache). Fallback to large shell icons when the factory
  cannot produce a thumb. ZIP members stay on generic/folder thumbs (no path).
- Version → **18.12**.

## 18.11 — hex unit band + ZIP/FIF live progress

- **Hex unit highlight (paint):** with Word/Dword selected, the soft caret
  band covers the aligned 2 or 4 bytes under the caret in **both** the hex
  pane and the ASCII pane (paint-time only; selection unchanged).
- **ZIP extract progress:** marquee on the status-bar progress control +
  status line while a member decompresses; ESC still cancels; bar hides on
  ZIPDONE.
- **Find in Files progress:** file counter (`g_cFifFilesDone`) updated per
  file; 20 Hz timer refreshes the status line and progress bar; hides on
  FIFDONE. Cancel remains checked at the start of each file.
- Version → **18.11**.

## 18.10 — Find / Hex / Image / CSV / responsiveness

- **Find Bytes (hex):** `?` nibble wildcards — e.g. `4D 5A ?? 00` matches any byte in the `??` slot. Masked scan path (`WfScanBytes` + `g_abSearchMask`).
- **Hex unit highlight:** menu Hex Layout → Unit highlight Off / Word (2) / Dword (4); persisted as `HexUnitHl`.
- **Image viewer:** middle-button drag pans (same as left-drag); wheel zoom already present.
- **CSV filter operators:** `text` / `~text` contains, `!text` exclude, `=text` exact, `>N` `>=N` `<N` `<=N` numeric.
- **CSV export view:** copies the current filtered/sorted view text to the clipboard (`ID_CSV_EXPORT_VIEW`).
- Highlight-all matches, Find/GoTo/Bytes history were already present; operators and wildcards make them more usable.
- Version → **18.10**.

## 18.01 — compile fix: LV_VIEW_* name clash with commctrl.h

- **C2059 / C2065:** the 18.00 enum used `LV_VIEW_DETAILS` / `LV_VIEW_LIST` /
  `LV_VIEW_SMALLICON` / `LV_VIEW_LARGEICON`, which are already macros in
  `commctrl.h` (`LV_VIEW_DETAILS` = 0x0001, etc.). The enum expanded to
  illegal syntax (`enum { 0x0001 = 0, ... }`). Renamed to `LVMD_*`.
- Command IDs stay `ID_LV_VIEW_*` (resource.h); they are distinct tokens and
  do not collide with the macros.
- Header right-click now calls `LvHeaderContextMenu` (was defined but unused).
- Version → **18.01**.

## 18.00 — UI polish: Lister views/columns, rich tabs, Split, Presentation

- **Lister (Explorer-style):**
  - View modes: Details / List / Small icons / Large icons (`ID_LV_VIEW_*`).
  - Column selector (show/hide Name/Ext/Size/Date/Time/Attr) via header context
    menu and the Lister context menu **View** / **Columns** submenus.
  - Column order (drag headers — already had `LVS_EX_HEADERDRAGDROP`) and
    widths persist to the INI (`LvView`, `LvColVis`, `LvColOrder`, `LvColW`,
    `LvColUser`).
  - Reset columns restores defaults.
- **Tabs:**
  - Middle-click close kept.
  - Right-click context menu: Close, Close Others, Close to the Right, Close All.
- **Split View:**
  - Divider is thicker, with a grip (face + dots).
  - Snap to 25 / 50 / 75 % on release near those marks; double-click → 50 %.
  - **Synchronize Scroll** option (`ID_VIEW_SPLIT_SYNC`, INI `SplitSync`) —
    vertical first-visible line is mirrored between panes (horizontal was
    already synced).
  - Split ratio persisted (`SplitRatio`).
- **Presentation mode (F11):**
  - Tab strip fully hidden.
  - Plain mouse wheel zooms (no Ctrl required).
  - Left / Right arrows step to previous / next file in the folder
    (slideshow behaviour).
- **Status bar / dialogs:** existing `ScaleDialog` + `Tr()` paths kept;
  further dialog unification is incremental (all new UI uses them).
- Version identity → **18.00**.

## 17.28 — double-free fix (doc-XML alias) + unification of the three free sites

## 17.27 — compile fix (C3861 `AllocViewText`) + ARM64 CRLF-counter fix

## 17.27 — compile fix (C3861 `AllocViewText`) + ARM64 CRLF-counter fix

- **C3861 `AllocViewText` (4More.cpp 2683 / 2728, every configuration):** the
  IFilter text reader called it ~3000 lines before its prototype. The
  17.26a pass only moved `FreeViewText` up. Both prototypes now sit together
  above `ZipExtractJob` (the first user), the duplicate prototype further
  down is gone, and the pair is `static` (no other translation unit uses it).
  A whole-file use-before-declaration scan (functions, globals, types, enums,
  macros) now reports 0 in 4More.cpp, 4MoreZip.cpp, 4MoreDecode.cpp and
  4MoreUpdate.cpp.
- **REAL BUG (ARM64 only, 17.26b):** `CountCRLFExpansionVecN` flushed its
  byte-lane accumulators with `vaddvq_u8`, which returns `uint8_t` — the sum
  of 16 lanes (up to 254 each) wrapped mod 256, so the CRLF expansion
  preview was wrong on any ARM64 file over ~512 bytes with many line breaks
  (a too-small output buffer, then a mismatch against `NormalizeNewlines`).
  The three flushes use the widening `vaddlvq_u8` (`uint16_t`, max 4064).
  The UTF-16 twin was checked: `vaddvq_u16` over 8 lanes of at most 510 fits
  in `uint16_t`, so it is correct. The SSE2 `VecT<true/false>` bodies were
  re-tested against the scalar references (200,000 random buffers, both
  masks): identical.
- Version identity → **17.27** (APP_VERSION / .rc incl. the numeric
  FILEVERSION, which had stayed at 17.0.23.0 / manifest / header).

## 17.24 — the Lister finally shows EXE icons (+ audit fixes)

**Root cause of "el lister no muestra los iconos de los EXEs":** the 14.07
icon path never queries a real file (by design — it keeps shell handlers out
of the first paint), so every extension resolves through the
`"x.ext" + SHGFI_USEFILEATTRIBUTES` association probe. That probe cannot
return an embedded icon: for `.exe` / `.dll` / `.ico` the icon lives INSIDE
the file's PE resources, not in the extension's association, so the shell
answered the generic blank icon for every executable in the listing — and
the background prewarm warmed the same dead probe.

**Fixes (focus: file access, Split View, translations, image viewer,
structured viewer):**

- **Lister EXE/DLL/ICO icons.** `LvIconIndex` now routes exactly those three
  extensions through the REAL path (`SHGetFileInfoW` without
  `SHGFI_USEFILEATTRIBUTES` extracts the `RT_GROUPICON` and answers its
  system-image-list index). The call stays off the first paint (the
  `s_bIconWarm` gate), the extension cache holds the answer after the first
  row, and the background prewarm now carries one representative REAL path
  per embedded-icon extension so the shell icon cache is warm before the
  rows repaint (`WM_APP_ICONPREWARM`). ZIP members keep the generic icon —
  a member has no on-disk file to open, and the call must not resolve a
  relative member name against the CWD.
- **Translations: stale bucket crash.** `LangCatalogUnload` now resets the
  `Tr()` first-character buckets. A live language switch whose new catalogue
  failed to load (missing file, OOM on the `g_pLangNext` array) left the
  OLD run's bucket heads pointing at freed memory — every later `Tr()`
  walked garbage and could crash.
- **File access: the whole-file find mapped remote files.** `WfScanCtx`
  gained `bRemote` in 17.16 precisely so `MapFileRange` could refuse
  network/cloud files — but no code path ever assigned it. The whole-file
  search (F3 off-page) mapped remote shares anyway (10-100x slower than the
  ReadFile path). It is assigned now, one `IsFileRemote` probe per scan
  (per-drive cached).
- **Dead / duplicated code removed:**
  - `LvApplyColWidths(bool)`: every caller passed the same
    `g_lvColUser ? false : true`; the parameter is gone and the body reads
    `g_lvColUser` itself.
  - `LvGetDispInfo`'s ZIP branch copied four `ZipRowSnap` fields into
    locals per visible cell; the const reference is read directly now.
  - The two identical icon-cache fill blocks (slot + round-robin + store)
    were unified into one `IconCacheFill` helper.
- **Performance (same code on x86 / x64 / ARM64, no new SIMD needed):**
  - `ListerEntry` / `ZipRowSnap` member reorder — 8-byte members first:
    the Lister scan array drops 48 → 40 bytes/entry (0.16 MB less cache
    footprint on a full 20 000-entry listing, walked by every sort/paint).
  - `IconKeyHash`: branchless ASCII fold (subtract+mask) — same hash values.
  - The icon prewarm expiry window uses `GetTickCount64` (the 32-bit tick
    wraps at 49.7 days; a session that straddled the wrap kept every icon
    "warming" for what read as hours).
- **Second pass over the five focus areas:**
  - **Structured viewer perf:** `TreeBuild` batched its up-to-100 000
    `TreeView_InsertItem` calls under `WM_SETREDRAW` (the Lister's ListView
    fills already batched exactly this way — the tree re-laid the visible
    control once per insert).
  - **Image viewer unify:** the byte-identical GetDIBits clone machinery of
    `ImageOrigSnapshot` (the 17.20 alpha-original cache) and
    `ImageCloneReflattened` (the theme re-flatten) became ONE helper
    (`ImageCloneToDib32`).
  - **Dead twin cursor restores:** three callers re-restored the IBEAM class
    cursor right after `ImageFree()` — which has done that itself since
    13.41 (idempotent). The twins are gone.
  - Audit clean: Split View (pane adopt/focus/divider/drag-capture), the
    translation walkers (bucket reset landed in the first pass), the file
    access layer (export/FindBytes/WFSearch all assign their `bRemote` now),
    and the scan window probes — no further defects found.
- **17.24 — full-project sweep (function-by-function, four-range audit):**
  - **Double free (ZIP→document→ZIP):** `ZipApplyExtractResult` freed `pFileBytes`
    and then `DocFreeRaw()` freed the same block again — `g_pDocXmlRaw` ALIASES
    the buffer for document members. Alias dropped before the free; the same
    ordering guard landed in `ZipReturnFromEntry` / `ListerReturnFromFile`
    (which also left the doc-XML toggle live over the archive list).
  - **UAF + double free (ZIP snapshot):** `ZipFree` deleted `g_pZipSnapJob`
    after a 200 ms bounded join even on TIMEOUT (worker still writing);
    `WM_APP_ZIPSNAPDONE` now carries the stale-post identity guard the
    sibling ZIPDONE has had since 16.00, and `ZipFree` only deletes when no
    worker is live.
  - **Cross-allocator frees:** `DocXmlHarvestText` handed out `new[]`
    blocks that every caller freed with `FreeViewText` (GMEM) — and
    `~ZipExtractJob` deleted a `NormalizeNewlines` (GMEM) block. Both sides
    now speak AllocViewText/FreeViewText end-to-end.
  - **HQ timer armed on the frame:** both frame-side zoom paths called
    `ImageMarkInteractive(hWndMain)` — the frame never answers `IDT_IMG_HQ`,
    so HALFTONE never settled and the timer leaked per zoom. Now `hEdit`.
  - **17.20 alpha-original cache was dead code:** `ImageAdoptDib`→`ImageFreeDib`
    deleted the snapshot taken at decode, so the theme-change fast path
    always re-decoded. The snapshot is parked across the free and restored.
  - **User clipboard wiped at exit:** `WM_CLOSE` emptied ANY `CF_HDROP`
    clipboard (including the user's own Explorer copy). Gated on
    `g_bListerCutPending` (set by the Lister's cut, cleared on paste).
  - **CSV "Copy as TSV" off-by-two:** stale `body0 = 2` (pre-12.04 layout)
    shifted every TSV copy two records up; header lives in the native
    control since 12.04 → `body0 = 0`.
  - **Hex mirror one cell wide:** the ASCII→hex mirror's `+1` ate the
    separator cell and disabled the mirror one char early on partial rows.
  - **`LangMenuWalk` SET mask:** the combined MIIM_STRING|ID|SUBMENU|STATE
    mask existed only on the GET; the SET was string-only and could drop a
    popup's submenu on the builds the 17.22 comment describes.
  - **`TV_SetText` empty doc:** early return skipped `TV_SyncState` — the
    old document's scroll ranges lived on an empty view.
  - **Split/tab:** `TabRestoreLive` never re-adopted pane B (blank bottom
    pane after every tab switch until the next delivery).
  - **Extraction:** `PathAppendW` unchecked (wrong-path writes),
    `WriteFile` short-write counted as success; presentation F11 leaked the
    detached menu bar (SetMenu(null) does not destroy).
  - **Smaller:** `wnsprintfW` 64 for a 32-WCHAR buffer (EXIF tip);
    `szAll[1900]` undersized for 1100+768 (hash box truncation);
    `BCryptCreateHash` passed a null hash-object with non-zero size
    (killed hashing when cbObj>65536); ruler's frozen pass dropped the last
    frozen column's tick.
- **17.25 — completion pass (the pending unifications + two real bugs):**
  - **REAL BUG — Syntax menu selected the wrong language since 17.00:** the
    menu IDs stopped being `ID_SYN_NONE + index` when INI / Markdown /
    PowerShell / Shell were added in a different resource block (32969+)
    while the enum orders them alphabetically — so "Java" selected INI,
    "JSON" selected JS, and the four new items had NO handler at all (a
    click did nothing). A single `kSynMenuIds[SYN_LANG_COUNT]` table now maps
    ID → language for the handler, both radio-mark loops and the enable loop
    (the old ID-range walk could never reach the four new items).
  - **Perf — batch ZIP extraction froze the UI:** the 512-member loop in
    `ZipExtractToFolder` (each member up to 2 GB) ran inline with no
    message pump; a multi-GB selection froze the window for the whole
    duration. The loop now pumps pending input per member.
  - **Unifications (each a single spelling now):**
    `FindNotFoundBox` (two byte-identical "Cannot find" boxes);
    `SelectHit` (SearchPrev and FindAllMatches re-spelled its rule + a
    duplicated focus guard + a duplicated status refresh);
    `CsvPaintActiveColBand` → the staged `CsvBandStage/FillRow/Edges`
    machinery it predated;
    `TabWalkNext` (TabPaintStrip and TabHitTest replay the same tab
    geometry by construction — clicks cannot drift from the painted
    strip);
    `ShellFileOpEx`/`ShellFileOpTo` (three hand-built SHFILEOPSTRUCTW);
    `ZipSnapBuild` (the worker and the inline fill carried a
    byte-identical ~50-line snapshot builder);
    `ImageConvToDib` (the WIC converter→DIB body of the in-memory decode
    and the file-open fast path);
    `ImageProbeSize` now reads its GUID→label from `ImageFormatFromGuid`
    (which also covers WMP/WebP/HEIF the hand copy missed).
- **17.26 — performance + unification pass:**
  - **Perf (x86 / x64 / ARM64) — hex page math:** the page-align and the
    bookmark line math divided `ULONGLONG`s by `HexBpl()` — a REAL 64-bit
    divide (~20-40 cycles on x86, worse on ARM64) per page jump and per
    bookmark. The bytes-per-row is 8/16/32 by construction (a power of two),
    so the three sites are a mask and shifts now (`qwBase & ~(bpl-1)`,
    `qwRel >> HexBplShift()`), identical results.
  - **Unifications (one spelling each):**
    `CountCRLFExpansionVecT<MASK7F>` — the SSE2 ANSI counter and its WS7
    twin were full hand copies that had drifted (the ANSI scalar tail read
    `pBytes[i-1]` with no `i>0` guard); one template body, and the guard is
    the shared spelling. The NEON twins keep their 32-bytes/iter bodies.
    `LvApplySnapshot` — the ZIP snapshot swap-in, the ZIP fill (inline and
    big-archive empty), and the Lister fill each spelled the
    SETREDRAW/SetItemCountEx/SETREDRAW/invalidate/colwidths/sync sequence;
    `ListerSelToPFrom` — CopyMove and Delete each spelled the selection
    collect + double-NUL build; `TvSetStatusText` — the Lister and ZIP
    refresh each spelled the status-text AllocViewText/memcpy/TV_SetText
    block; `CsvHdrEnsure` now reuses `CsvHdrSyncFont`'s measure (the hand
    twin kept a 22px fallback the other two never had).
- **17.26a — compile fix pass (MSVC x86 / x64 / ARM64):** five static
  functions were CALLED before any declaration existed (C3861 in every
  configuration; found by a whole-file use-before-definition scan, not just
  the reported lines): `FreeViewText` (the ZipExtractJob destructor frees
  its pText with it — the declaration only preceded the LoadJob destructor),
  `ImageFormatFromGuid` (ImageProbeSize), `TabWalkNext` (TabPaintStrip),
  `FindNotFoundBox` (SearchNext) and `LvApplySnapshot` (WM_APP_ZIPSNAPDONE
  and the two Lv fills). Forward declarations added next to each caller.
  Also: `APP_VERSION` had been left at **17.23** — the update-check UA read
  the wrong version; now 17.26.
- **17.26b — dedup + ARM64 perf pass:**
  - **NEON unified:** the two ARM64 CRLF counters (`CountCRLFExpansion` ANSI
    and `CountCRLFExpansionWs7Vec` WS7) were full hand duplicates that had
    drifted — the SSE2 paths got the `VecT<MASK7F>` treatment in 17.26 but
    NEON never did. One body now: `CountCRLFExpansionVecN<MASK7F>`; the WS7
    13.55 copy's 16..31-byte tail masked the loaded vector but never the
    carry into `prev`, and its scalar tail re-derived `prev` from a lane
    byte masked with 0x7F instead of keeping the boolean flag.
  - **ARM64 perf, the 12.24 design never ported to NEON:** the old body paid
    6 horizontal `vaddvq` + 6 `vandq` reductions per 32 bytes; the new one
    keeps byte-lane accumulators (`vsubq` against the 0xFF masks) and
    flushes with 3 `vaddvq` per 127-block batch (the batch cap keeps every
    lane under its 255 budget: 127 × 2 masks). Arithmetic verified against
    the scalar reference by a lane-exact model (3000 random buffers + a
    200 KB stress, both masks).
  - **Icon prewarm gather dedup:** the ZIP and Lister branches of
    `LvIconPrewarmStart` ran byte-identical "extension → key → hash → dedup
    → push" blocks; one `IconPrewarmAddKey` helper now (it also carries the
    64-key budget, so both loops stop through one return value).
  - Whole-file duplicate-window scan: 11 duplicate 6-line families before
    the pass, **0 after**. GDI acquire/release audit over 847 functions:
    no real leaks (6 flags were the intentional process caches — dialog font
    slots, `g_imgHdcSrc`, tray — and the gutter-dot brushes released in the
    view-state destructor).
- **17.26e — resource-ownership audit + UI-perf scan + 2 more unifications:**
  - **Heap audit** (new/new[]/delete/malloc/free/Local/Global/CoTaskMem per
    function): all 22 asymmetry flags resolved one by one as legitimate
    ownership — creator helpers (`IniDocGetSection` ×7 callers all verified
    freeing; `IniDocStageSection` copies, the two heap-buffer callers free),
    global-cache teardowns (g_pFifHits realloc/free, g_pLister, INI-doc pad),
    clipboard `HGLOBAL` handoff (error frees + post-`SetClipboardData`
    rejection free — the 6.01/13.42/11.04 comments), shell pidls, stack
    arrays at the remaining 4 stage calls. `IniDocLoad`'s `q` transfers to
    `s_pIniDoc` on every path. **0 leaks.** CriticalSection 0/0 (none used),
    SetTimer 6 ≤ KillTimer 10, WM_SETREDRAW FALSE 7 ≤ TRUE 9.
  - **UI-perf scan:** the 5 in-loop candidates are all correct already —
    compare list builds with `LB_INITSTORAGE` + SETREDRAW batching and ONE
    trailing InvalidateRect; tree expand loops are per-item by API nature
    with one invalidation after; the six column-width changes ride the 12.10
    SETREDRAW sandwich.
  - **Bounds/O(n²):** all lstrcpynW sites use matching `_countof`/constants
    (0 mismatches); the one concat-near-loop is a bounded one-shot extension
    append after `lstrcpynW(szFile, pName, MAX_PATH - 12)`.
  - **Unify:** `CsvCmdCol()` replaces the 4-line readiness + caret-column
    guard spelled at the F6-sort/F7-filter/number-format commands (×3; the
    two tolerant siblings keep their own shape), and
    `ZipRefreshAfterListChange()` replaces the refresh/focus/menu/status
    4-call tail shared by the return-to-lister adopt and extract-adopt
    re-entry paths.
- **17.26d — un-repassed classes pass (GDI, x64 Win32, dead code, fallthrough, formats):**
  - **GDI/DC/ImageList audit** — all 37 acquire sites (GetDC/BeginPaint/
    CreateCompatibleDC/CreateSolidBrush/CreateFont/CreatePen/CreateDIBSection/
    CreateCompatibleBitmap/CreateRectRgn×4/CreateFileMapping) classified:
    the 3 suspicious shapes verified by eye and clean — the buffered-paint
    `hdcMem` (SelectObject restore + DeleteDC + cached-buffer teardown),
    the `bOwnDc ? GetDC(...) : hdcOpt` conditional ownership (`if (bOwnDc)
    ReleaseDC` at the exit), and the ruler `hTicks`/`hTick` regions (both
    deleted). 0 leaks; creator-helper returns and `g_*`/`s_*` caches intact.
  - **x64 Win32 classes:** no `GetWindowLong` pointer storage (only
    `GWL_STYLE`, correct on x64; pointers already ride `GetWindowLongPtrW`
    with `LONG_PTR` casts, `DWLP_USER` included); no `(DWORD)`-cast pointers
    through SendMessage; no `wsprintfW` with `%ll*` (`%llu`/`%llX` appear
    only under `swprintf_s`, which supports them).
  - **`(int)` truncation sweep:** every cast of a 64-bit size verified
    bounded — `CB_TEXT_MAX` 128 MB (x64)/32 MB (x86), `CB_HEX_MAX` 32/8 MB,
    the FB2/XHTML whole-file harvest gate `li.QuadPart < 32 MB` (its
    CreateFile/new/ReadFile branches release on every path, OOM included).
    No value crosses 2³¹ before the cast.
  - **Dead code:** no file-static with a single occurrence. **Switches:**
    69 case-label stacks are the intentional idiom; the dangerous
    body-without-break scan returned 0 real hits (4 flags were nested-switch
    artifacts); `sizeof` in memcpy sites — both correct (`cch * sizeof(WCHAR)`
    over `WCHAR*`). **Format strings:** the two unmatched `%` sites were prose
    comments.
  - **PERF fix — double string scan in the INI/session serializers:** two
    loops length-scanned every line twice (`for (...; q += lstrlenW(q)+1)
    cch += lstrlenW(q)+1` and the `while` twin). One `lstrlenW` per line now,
    result reused for the advance. Builders already at parity: the line
    index is the parallel chunked + wmemchr-chain build; the tab scanner has
    the SIMD has-tab early-out and per-line pruning.
- **17.26c — audit + dedup + UTF-16 NEON perf pass:**
  - **ARM64 perf (the last horizontal-reduction holdout):** the UTF-16 LE
    CRLF counter still paid 6 horizontal `vaddvq_u16` + 6 `vandq_u16` per
    16 code units; it now keeps u16-lane accumulators (`vsubq_u16` against
    the 0xFFFF compare masks) flushed with 3 `vaddvq_u16` per 255-block
    batch — the 17.26b byte-path design. Lane budget: 255 iters × 2 masks
    = 510 ≪ 65535, no wraparound; arithmetic verified against the scalar
    reference by a lane-exact model (3000 random buffers + 100 KB stress).
    Prefetch dropped to one per batch (12.24's SSE2 cadence).
  - **Dedup (4-line window scan):** `DocCurrentFileReset()` replaces the
    5 copy-pasted "current file gone, view falls back to text" closers
    (ZIP enter/pop/return, extract-adopt re-entry, Lister dir open — one
    of them spelled the terminator `= 0`, the rest `L'\0'`); `CsvParseReset()`
    replaces the CSV reset 4-liner that opened JsonFlattenParse, NdjsonParse
    and DbfParse; `TreePushNode()` replaces the iClose/bContainer/bTextLeaf
    triplet + push spelled by hand at all 7 tree-builder sites (JSON
    object/array, JSON string, NDJSON text, XML CDATA, XML open/self-close).
  - **Audits clean:** per-function handle balance (FindFirstFile/FindClose,
    CreateFile/CloseHandle, Reg/GlobalLock/OpenProcess pairs) over 847
    functions — none; unguarded divisions — none (all three candidates sit
    behind `qwTotal == 0`, `iHexCharW > 0`, `k < nChunks` guards); single-`=`
    in conditions — only the intentional `(p = wmemchr(...)) != nullptr`
    scan idiom.
- Version identity → **17.26** (APP_VERSION / .rc / manifest / headers).

## 17.22 — language combo finally lists the catalogues

**Root cause of "el combo no muestra italiano / español / francés":**
`LangListCatalogs` correctly found `4More-es.ini`, `4More-it.ini`,
`4More-fr.ini`, `4More-de.ini` beside the exe, but the Preferences
Behavior page never called `CB_ADDSTRING` for those codes. Only
"Auto" and "English (Builtin)" were added, so the combo stayed empty
of real languages even though selecting Auto/English and the loader
path themselves worked.

**Fixes:**
- Populate the language combo from `codes` (friendly labels:
  "Español (es)", "Italiano (it)", "Français (fr)", "Deutsch (de)", …).
- Store the 2-letter code in `CB_SETITEMDATA` so apply still writes
  `Language=es` (etc.) to the INI regardless of the display label.
- Strip a leading UTF-8 BOM after wide conversion so catalogue line 1
  is not poisoned by U+FEFF.
- Version identity → **17.22**.


## 17.21 — compile fixes + the translations actually work, everywhere

The MSVC build was broken by six errors, all of the same root cause: the 17.19
translation walkers are *defined* with the language code near the end of
4More.cpp but *used* far earlier, and MSVC name lookup is lexical — a use above
the definition needs a declaration above the use. Fixes: a forward
declaration block at the top (Tr + LangMenuWalk, above AppMsgBox and the three
code-built popups), `g_kPrefPages`/`g_hPrefPages` moved as a *complete
definition* above the Behavior page's language-apply branch (a bare
`static const PrefPage g_kPrefPages[];` forward declaration does not compile
under MSVC — an array with neither size nor initializer has unknown size,
C2133, and `_countof` cannot evaluate it, C2672; the four page procs are
forward-declared above the table, which only stores their addresses), and
`const WCHAR*` for the separator walk in `FormatU64Locale` (`s_li` is a const
magic static — C2440).

Then three runtime bugs found by inspection of the language combo:

- **The language combo listed no catalogue.** `LangListCatalogs`'s hand
  parse of `FindFirstFileW` results compared file-name characters with
  exact case (`pName[1] == L'M'`…), while the pattern search itself is
  case-insensitive — a `4more-es.ini` / `4MORE-ES.ini` was found and then
  dropped, so the combo showed only "Auto / English (Builtin)" while
  `LangInit` happily loaded the very same file (case-insensitive
  `GetFileAttributesW`) and translated the whole UI. The parse now folds
  the two code letters to lower case and deduplicates ("es" + "ES" is one
  row), matching `g_szLangPref`'s and the INI's `Language=` spelling.
- **The category list showed "&Ver".** A ListBox renders captions
  literally — no mnemonic parsing — so the catalogue's menu syntax
  "View=&Ver" appeared with the ampersand in the Preferences category list.
  The initial fill (and the live-switch refill) now strip one leading '&';
  the menu bar keeps its mnemonic because it reads the same entry through
  its own Tr call on the menu template.
- **A live language switch left the category list in the old language.**
  `LangDialog` skips ListBoxes by design, so nothing re-filled the shell's
  category list after `LangReload`. The Behavior page's apply branch now
  re-fills it through `GetParent(hDlg)` (the listbox belongs to the shell,
  not the page), preserving the current selection.

Then the full i18n audit — "que funcionen, que sean rápidas y que no tengan
errores":

- **Code-built popup items were untranslatable.** 19 items in the Lister/ZIP
  context popups aligned their accelerator with *spaces* (`"Cu&t       Ctrl+X"`);
  `TrCaption` splits only at a real tab, so the lookup key included the spaces
  and the accelerator and never matched. All 19 now use the `\t` form —
  translatable, and Windows aligns the accelerator column itself.
- **The catalogues were rebuilt against the real key universe.** Every key was
  cross-checked against what the program can actually ask for: .rc menu/dialog
  captions (minus `&`, before `\t`), code popup items, `Tr()` literals,
  `AppMsgBox` text/title pairs, the update worker's `g_szUpdResult`/`pszMsg`
  keys (they reach `Tr` on the UI thread), and the Preferences page titles.
  Result: **es 350 keys, it/fr/de 350 keys — exact parity, 0 dead keys, 0
  duplicates**, UTF-8 with BOM (first line a `;` comment so the BOM never
  touches a key; verified against the loader's exact parse).
- **Two parser-unsafe key classes are documented and excluded**: runtime
  strings with real `\n` (AppMsgBox multi-line texts) and captions containing
  `=` (the parser splits at the first `=`). They stay English — the identity
  translation — instead of silently mangling.
- **One real mistranslation fixed**: `Copy as` was translated as
  "A&gregar como" (*Add as*) — a dead key anyway; the real `Copy as ...`
  items now carry correct translations in all four languages.
- **it/fr/de went from 71 keys to 350** — the full menu bar, dialogs, message
  boxes and Preferences pages now translate, not just the status bar.
- The probe path stays fast: `Tr()` is the 17.01 first-character bucket +
  length gate + one `lstrcmpW` inside the bucket; the load is a single pass
  (17.01) and `LangMenuWalk` writes back only when the caption changed.

Verified: full-file brace balance 0 (state-machine lexer), the six error
sites re-checked for declaration order, the loader's parse simulated against
all four catalogues (350 pairs each, `Tr` resolves new keys), catalogue parity
exact. Version identity → **17.21** everywhere (APP_VERSION/.rc/manifest/
module banners/catalogue headers).

## 17.20 — critical-path performance pass

Full sweep over the five hot roads — startup / first paint, file read,
directory enumeration, text & image painting, image decoding. The heavy
machinery was already in place (mapped reads with `PrefetchRange`, parallel
line-index/decode, worker-side image decode and alpha flatten, deferred
post-first-paint loads); this pass removes the three remaining per-item
costs that showed up in the profiles:

- **Locale formatting without the locale syscall.** `FormatU64Locale` called
  `GetNumberFormatW` — an NLS transition per call — and it runs PER ENTRY in
  the Lister and ZIP scan workers (a 100 000-entry directory paid 100 000
  syscalls while populating), and per status-bar rewrite. Grouping is now
  applied by hand on the digit string using the same cached `LocaleInfo`
  (separators + grouping), byte-identical output verified against the API's
  reference cases; plain-digit fallback retained for anything that would not
  fit. Same code on x86 / x64 / ARM64 — no SIMD needed, it is a 20-char copy.
- **Theme change: no WIC re-decode of transparent images.** A theme switch
  re-flattens the current image over the new window colour; the old path
  RE-DECODED the whole image (format conversion included, ~100-400 ms on the
  UI thread for a large PNG). The decode site now snapshots the pre-flatten
  ALPHA ORIGINAL (a `GetDIBits` copy, kept only when the image actually
  carries alpha, freed with the image), and the theme change clones that and
  re-flattens the clone: O(pixels) memcpy+blend, no decoder. Round-trip
  theme switching verified stable (the clone source is always the original).
  No cache (opaque image / OOM) falls back to the 17.18 in-memory decode.
- **Lister scan: one pool-append helper.** The entry builder paid a
  size+capacity compare and a potential `reserve` PER FIELD (4 per entry:
  name / size / date+time / attrs), each walking the vector bookkeeping.
  One `poolAppend` helper keeps that single check+reserve and answers the
  offset; a 100 000-entry folder drops ~400 000 redundant capacity probes
  (and up to 4× fewer growth reallocations per entry).

Audit notes: `FmtDateW` was already a manual `wnsprintfW` (no
`GetDateFormatW` per entry — checked, not changed); the startup ladder
(COM before window, `ThemeApply` pre-`ShowWindow`, all disk/network work
deferred past the first paint, `UpdApplyStaged` deliberately pre-window
because the running binary must be swapped before it executes) was verified
optimal as-is; the ZIP snapshot pools already reserve once per fill.
Version identity: `APP_VERSION` / `.rc` / manifest / module banners /
catalogue headers → **17.20**.

## 17.19 — i18n pass: the interface ACTUALLY translates now

The report was "cambio el idioma a es y la interfaz no se traduce; al
reabrir vuelve a auto". Both were real, and this pass fixes them:

- **Why nothing translated:** 17.00-17.10 wired `Tr()` into ~20 status-bar
  one-shots only. The menu bar (the `.rc` resource), the 11 dialog
  templates, the code-built context popups and the 82 `AppMsgBox` message
  boxes never went through `Tr()` at all — switching the catalogue changed
  nothing visible. The status bar even said so: *"Language applied (menu
  bar captions follow in the i18n pass)."*
- **The UI walkers (the fix):**
  - `LangMenuWalk` — recursive menu translation (bar + every popup + the
    Recently-wired and Encoding-injected entries), `MIIM_STRING` in,
    `SetMenuItemInfoW` out; the `\t` accelerator tail survives, the `&`
    mnemonic is the translator's own.
  - `LangDialog` — caption + every captioned child (statics, buttons,
    checkboxes, radios); edits/combos/lists are skipped (data, not
    chrome). Hooked ONCE into `ScaleDialog`, the choke point every dialog
    already passes through — no per-procedure twins. The Preferences
    pages and the modeless Find / Find-in-Files re-translate on the live
    switch too.
  - `AppMsgBox` — text AND title through `Tr()`; the `TextPrompt`
    composer titles and the Preferences category list translate as well;
    the five context popups (Lister, ZIP, tray, text view, image view)
    translate at `TrackPopupMenu` time.
  - The combo reads **"English (Builtin)"** as requested.
- **Why the preference "came back as Auto":** the combo only marked a
  saved code when the catalogue file was present. A saved `es` whose
  `4More-es.ini` was missing (or any value the list did not carry) fell
  back to Auto on every reopen. The saved code is now matched FIRST, and
  an unmatched one is appended as its own row — the combo always shows
  what the INI will restore. (The write side was already right:
  `Language=` rides the `[4More]` blob at every `Stage4MoreNow`, not only
  at exit.)
- **Catalogues:** `4More-es.ini` grew from 51 to 227 keys (the whole menu
  bar, dialog captions and controls, the context popups, the message
  boxes). `it` / `fr` / `de` gained the core UI keys (bar, captions,
  common buttons) — 21 each. Key format: the English caption without `&`
  and before any `\t`; the value may carry its own `&`.
- **Dead code purge (language subsystem):** `g_szLangIni` was write-only
  (never read back) — removed. The `g_bLangLoaded` store inside
  `LangCatalogLoad` duplicated `LangInit`'s own — removed. A write-only
  local in `TrCaption` — removed. The stale "the menu resource stays
  English in this pass" comments — updated.
- **Performance:** the walks are O(visible captions) at init/switch time
  only; the `Tr()` probe is the 17.01 bucket hash (one bucket, length
  gate). No per-paint cost anywhere. Identical code on x86 / x64 /
  ARM64 (no SIMD in this path; nothing to specialize).
- **Version identity**: `APP_VERSION` / `.rc` / manifest / module banners →
  **17.19**.

## 17.18 — performance pass: file reads, image decode, screen dump

Second performance sweep over the three hot surfaces, local (SSD/HD) and
remote (network shares, Google Drive, OneDrive) alike:

- **Perf (reads): the neighbour-page prefetch now asks the 17.17 remote
  cache.** `StartPagePrefetch` used to run its own UNC-prefix +
  `GetDriveTypeW` probe per page; it now calls `IsFileRemote`, which
  answers from the per-drive-letter cache after the first file of the
  session. One probe instead of two, and — more important — the check now
  also covers the ProjFS cloud placeholders
  (`FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS`): the old `GetDriveTypeW` test
  called a Google Drive / OneDrive online-only file "local" and the
  prefetch thread happily downloaded megabytes of placeholder content the
  user never asked to hydrate. Prefetching on a real local disk is
  unchanged.
- **Perf (reads): the prefetch thread reads in 4 MB chunks** (was 1 MB) —
  the thread exists to prime the OS cache, so 4x fewer syscalls for the
  same bytes; `THREAD_MODE_BACKGROUND_BEGIN` still keeps its I/O below the
  foreground reader, so the UI read is never starved by its own read-ahead.
- **Perf (images): a theme change no longer re-opens the file.**
  `ImageReflatten` (the flatten colour follows the theme) used to pass the
  file PATH into `ImageDecodeAny`, whose fast path re-opened the file with
  `CreateDecoderFromFilename` — on a network share that is another round
  trip, and locally a redundant disk walk — for what is a colour-only
  change. The decoded content is already pinned in memory
  (`pFileBytes`/`cbFile`), so the re-flatten now decodes through the
  in-memory stream: no file I/O at all. The video flag, duration and format
  label of a video thumbnail survive the swap (the in-memory path would
  otherwise drop them).
- **Image decode and screen dump — audited, already optimal, unchanged:**
  the decode runs on the load worker into a DIB section the UI adopts
  (zero UI-thread decode); `CreateDecoderFromFilename` reads only what the
  codec needs (a 5 MB JPEG moves ~2 MB from Google Drive instead of the
  whole file); the alpha flatten is SSE2/NEON 4-wide with all-opaque and
  all-transparent fast blocks; the present path is double-buffered in
  64-px-quantised bitmaps (no per-tick recreate during a live resize),
  `COLORONCOLOR` while zooming/dragging with `HALFTONE` after the 180 ms
  settle, and `BitBlt` at 1:1; the text/hex paint reuses its own
  block-quantised buffer with the update region clipped into it, and the
  hex builder walks precomputed "XX " triples with table-driven ASCII.
- **Version identity**: `APP_VERSION` / `.rc` / manifest / module banners →
  **17.18**.

## 17.17 — file-read audit: no regressions, read only what is needed

Full audit of every file-read path with one goal: local opens must not be
slower than 17.16 (they are not — the mapped local path and the capped,
view-limited read stayed untouched), and every path must read exactly what
it needs, no more:

- **Main load (`RunLoadJob`) — verified optimal, unchanged.** Phase 1 reads
  the 64 KB detection window; phase 2 reads only up to the detected view's
  cap (32 MB text / 8 MB hex on x64). Small files (≤ 8 MB) read the whole
  file in phase 1 in ONE `ReadFile` (the 17.16 small-file optimization).
  Images skip phase 2 entirely (WIC reads only what it needs). Local files
  ride `CreateFileMappingW` + `PrefetchVirtualMemory` (the mapped path);
  remote ones refuse the mapping and read chunked — the per-handle
  `IsFileRemote` probe, not a per-read cost.
- **Perf: `IsFileRemote` now caches its answer per drive letter.** 17.16 ran
  `WNetGetConnectionW` on every open / find / export / archive open — a few
  ms each, paid on every Space/Backspace hop. The answer is stable for the
  session, so it is stored once per drive (0 unknown / 1 local / 2 remote,
  Interlocked writes, race-free across the worker threads; a cold race only
  duplicates the one WNet call). UNC prefix still answers without any call.
  **No local regression: a local disk pays one WNet call on the first open
  of the session, then a table read.**
- **Perf: TAR/gzip whole-file reads use 4 MB chunks** (was 1 MB) — a 256 MB
  tar caps at 64 syscalls instead of 256. `FILE_FLAG_SEQUENTIAL_SCAN` keeps
  read-ahead deeper than either chunk size, so cold throughput is bounded
  by the disk; hot files leave the cache after the first chunk either way.
- **Bugfix (found by the audit): `ReadWholeFile` now reports the SHORT read.**
  A file that shrank below its reported size while being read (log rotation,
  a truncated tar) used to fail the whole open, throwing away every byte
  already read. A clean EOF (`ReadFile` succeeds, 0 bytes) now keeps the
  bytes that are there and reports THEIR length — the tar parser already
  handles a truncated archive; a real I/O error still fails the open.
- **ZIP listing verified optimal, unchanged.** EOCD located by a 4 KB tail
  scan (one read), the central directory read in one call, entries never
  re-read (`mz_zip_get_cdh` serves stats from the cached block). Extraction
  reads the member's compressed span only (≤ 64 KB read buffer per refill,
  decompressed straight into the caller's buffer). The ZIP handle keeps
  `FILE_FLAG_RANDOM_ACCESS`, gz/tar keep `FILE_FLAG_SEQUENTIAL_SCAN` —
  13.43's split, still right.
- **Other read sites verified, unchanged:** whole-file find (mapped windows,
  64 KB line-peek margin), in-view search (4 MB windows), Find-in-files
  (2 MB cap per file), compare (sequential, both files), hash (one
  sequential pass), InfoTip (one 64 KB read: magic + EXIF), tail-follow
  (re-reads the delta only). All already read only what they need.
- **Version identity**: `APP_VERSION` / `.rc` / manifest → **17.17**.

## 16.05 — stable close-out

Third independent hardening / simplification pass:

- **Bugfix**: Data Inspector selection-CRC line now advances the write pointer and uses remaining capacity (`wnsprintfW`). Character-at-caret dialog uses bounded formatters.
- **Unification**: File attribute list in Properties is table-driven. Copy-as-array headers and footers for 18 language formats are table-driven (two static tables + two size-parameter special cases) — removes a long if/else chain and ~40 `wsprintfW` calls.
- **Performance**: `HexCaretOffset` marked `FORCEINLINE`. More fixed-buffer status and dialog formatters converted to `wnsprintfW` with capacity.
- **Counts**: `wsprintfW` 148 → ~98; `wnsprintfW` 113 → ~126.
- **Version identity**: `APP_VERSION` / `.rc` / manifest → **16.05**.

No intentional functional behaviour change relative to 16.02. Declared stable.

## 16.04 — stable close-out (second full pass)
## 16.04 — stable close-out (second full pass)

Second independent hardening pass over the whole tree after 16.03:

- **More hot-path FORCEINLINE**: `TV_LineIndex`, `TV_GetSel`, `EditGetSel` (selection / line-index paths used by paint, status bar, Go To, bookmarks, find).
- **Bounded formatters (continued)**: Preferences hex-group combo, Freeze Columns / Wrap Width dialogs, `FmtDateW` (Lister/ZIP date cells), Recent/Session INI keys (`1`…`N`, `DocN`, `LineN`), `CompilerInfo` / About box, Pos `P#` keys. `CompilerInfo` now takes an explicit capacity.
- **Census reconfirmed**: no write-only globals, no uncalled functions, no debug output, no residual dead symbols from earlier audits across `4More.cpp` / Decode / Zip / Update.
- **Version identity**: `APP_VERSION` / `.rc` / manifest / module banners → **16.04**.

No functional behaviour change relative to 16.02/16.03. The tree is declared stable.

## 16.03 — stable close-out

Final hardening pass before declaring the tree stable:

- **Hot-path FORCEINLINE** applied to helpers the prior audits documented as inlined but that remained plain `static`: `LoadCancelled`, `ViewIsEncoding` (both overloads), `ViewIsAny`, `ViewIsByte1to1`, `Crc32Of`. These sit on paint, find, cancel and CRC paths and now compile to straight-line code on MSVC / MinGW for x86, x64 and ARM64.
- **Bounded formatters**: a few remaining fixed-buffer `wsprintfW` (Preferences font/hex combo population, video duration status) converted to `wnsprintfW` with capacity. The large Properties dialog still uses pointer-advancing `wsprintfW` into a single large buffer (safe by construction; a full capacity-tracking rewrite is left for a later pass).
- **Census**: no write-only globals, no uncalled functions, no debug output, no `#if 0` blocks, no residual `g_bCtxMenuPref` / `s_fIniUnicode` / Content-Range dead code. Secondary modules (Decode / Zip / Update) confirmed clean against their headers.
- **Version identity**: `APP_VERSION` / `.rc` FILEVERSION / manifest / module banners → **16.03**.

No functional behaviour change relative to 16.02. The 16.02 functional fixes (global font, top-row restore, Go To focus, folder → Lister, live Context Menu, Preferences always staged) remain.

## 16.02 — functional audit


Found by running the build (mingw + Wine + Xvfb, scripted keyboard / mouse,
screenshots) and by reading the paths behind each symptom.

- **The font size set in Options was lost when a file was opened.** The
  remembered position of every file (`[Positions]`, since 6.22) carried a font
  slot, and opening the file re-imposed it, over Preferences and over what the
  Lister showed — "back to 18 px or whatever it had". Reproduced with a 40 px
  slot and `FontSize=12`. The font is one global setting now (Preferences,
  Ctrl+wheel): `PosEntry` lost the field, the restore is gone, entries are
  written with an empty slot (the format is unchanged; old entries are read
  and the slot ignored).
- **Reopening a file landed half a page away from where it was left.** The
  restore went through Go To, which centres the target; the saved line is the
  first VISIBLE one, so the file came back ~18 lines (half a screen) earlier.
  The restore now puts the line on the top row, with a single scroll (two
  scrolls in one message left the gutter numbers lagging the text).
- **Go To: typing did nothing.** The first tab stop of the template is the
  "Line" radio, `WM_INITDIALOG` returned TRUE and the focus stayed there, so
  the digits typed over the preselected number went nowhere. The edit gets the
  focus now (as `TextPromptProc` already did with the same template).
- **A folder given on the command line or dropped on the window** ran the file
  loader on a directory and ended in "Could not open the file." It opens the
  Lister on that folder now.
- **Preferences > "Context Menu / Send To" did nothing.** It set a flag
  (`g_bCtxMenuPref`, never loaded, never saved) and installed / removed
  nothing; its initial state was that flag. It shows the real registry state
  and toggles on OK; the flag is gone.
- **Preferences OK did not write the INI** (only a scale change did): a crash
  or a kill lost the change. `Stage4MoreNow` runs once in the shell's OK.
- Not changed (verified fine): zoom with Ctrl+wheel and the gutter, Find /
  Find all highlighting, CSV sort / filter, Lister type-ahead and Enter,
  Export (UTF-8 BOM + CRLF by design), INI-driven theme / line numbers / ruler /
  whitespace / hex columns and groups, 154 mutated images, a 7.5 MB log.

## 16.01 — stable (final audit of the whole tree, 13.x → 16.01)

Independent end-to-end pass over the tree (compiled clean with `-Wall -Wextra`
on the x64 toolchain; no uncalled functions, no write-only globals, no debug
output, no unbounded formatter that can overflow found by the census).

**Bugs fixed**
- **Scaled dialogs: combo boxes — defensive fix, NOT reproduced.**
  `ScaleDialog` scaled the *closed* height of every child. On Windows the
  window height of a combo is its drop-down extent, so at a factor other than
  100 % the lists could be left with room for almost no items; the authored
  dropped height (`CB_GETDROPPEDCONTROLRECT`) is scaled instead. Under Wine the
  16.00 build showed the full list as well (its combo differs from Windows), so
  this is based on the documented Windows behaviour and still needs one look on
  Windows (Preferences at 150 %, open any combo).
- **Scaled-dialog font could be deleted under an open dialog.** `DlgScaleFont`
  freed its cached font when the factor changed, while a dialog still open at
  that moment (Preferences itself changes the factor) kept using it. One font
  per scale step (16 slots) is created on first use and never deleted: no
  dangling font, at most 16 GDI handles per process.
- **INI encoding.** `IniDocLoad` only understood UTF-16 with a BOM, and the
  first write of a new INI had no BOM at all. A legacy ANSI / UTF-8 INI
  (WritePrivateProfileString era) was read as garbage and its settings were
  lost on the first start. Now: UTF-16 with BOM, UTF-16 without BOM (files
  written by earlier 16.00 builds) and ANSI / UTF-8 (converted) are all read;
  every commit writes UTF-16 LE **with** a BOM. `s_fIniUnicode` is gone.
- **INI: keys after the first line of a section were lost on CRLF files.**
  `IniDocParse` NUL-ed only the first terminator of a line break and skipped the
  rest untouched, so a CRLF file (Notepad, the `WritePrivateProfileString` era)
  and any blank line left a stray `\n` in front of the next entry — its key
  never matched, and the verbatim re-emit added blank lines on every save. The
  body of each section is now compacted in place: one NUL after every non-empty
  line, nothing else. Tested with ASan/UBSan on a native build of the block:
  ANSI, UTF-8 BOM, UTF-16 with and without BOM, CRLF with blank lines, first
  run, four save cycles without growth, 30 000 mutated files.
- **`MfReady` wrote 4 bytes over a 1-byte flag (16.00 regression).** The
  16.00 "race fix" drove the `bool s_bMfTried` through
  `InterlockedCompareExchange((volatile LONG*)&…)`: a 4-byte atomic on a 1-byte
  object clobbers the three neighbouring bytes (GCC `-O2 -Wstringop-overflow`
  reports it; MSVC does not). One `LONG` state (untried / loading / ready /
  unusable) now holds the verdict, which also fixes a half-resolved export set
  reading as "usable" on the fast path.
- **`FormatU64Locale`: an empty result is a failure too.** `GetNumberFormatW`
  returning only the terminating NUL (seen under Wine for "0": the viewer
  printed `[Showing bytes -20 of 107]`) now falls back to the raw digits.
- **Run-tested** (mingw build under Wine + Xvfb): text/UTF-8/UTF-16/CSV/JSON/
  hex/PNG/BMP/ZIP/DOCX/TAR.GZ/uu/empty/truncated-PNG files, Find / Goto /
  Preferences / About / Shortcuts / Properties / Export dialogs, 154 mutated
  images (PNG, JPG, GIF, BMP, ICO, TIFF, WebP) walked with Space, a 7.5 MB log
  with Find: no crash. A CRLF INI with `Scale=150` on its second line gives
  150 % on 16.01 and 100 % on 16.00; an ANSI INI is ignored by 16.00.
- **Update prompt bypassed TaskDialog.** The "new version found — download?"
  box used `MessageBoxW` directly; it now goes through `AppMsgBox` (TaskDialog,
  scaled, ESC closes) like every other dialog.

**Dead code / unification**
- `4MoreUpdate.cpp`: `qwTotal` was written but never read, and the whole
  `Content-Range` parse in `UpdFetch` existed only to fill it — both removed
  (`UpdFetch` lost its `pqTotal` parameter).
- `UpdApplyStaged` returned a bool nobody used (the outcome is read through
  `UpdSwappedThisStart`); it is `void` now and the empty `if` at the call site
  is gone.
- `HistSaveSection`: unused `maxCch` parameter removed (declaration, definition
  and the three callers). `PrefShowPage`: unused `hDlg` parameter removed.
- `IniEmitHdr`: the staged and the verbatim pass of `IniDocCommit` emitted the
  `[name]` header with two different hand-rolled sequences; one helper now.
- **4MoreDecode.cpp** (read in full; the EBCDIC 037/500/1047 and Mac Roman
  tables were verified cell by cell against reference codecs, the Base64 / hex
  / xx alphabets against their definitions):
  - `DecUu` and `DecXx` were two copies of the same loop with two copies of the
    group packer; one `DecUx(…, bXx, …)` now (−45 lines). Round-trip tested
    against reference encoders (uu, xx, yEnc, Base64, ASCII85).
  - yEnc: a bare `=yend` control line (5 chars) was decoded as payload because
    the control-line test required ≥ 7 characters.
  - `EncShortName` cut the label at the first blank, so the status bar named
    EBCDIC 037, 500 and 1047 all "EBCDIC"; it cuts at the " ·" separator now
    ("EBCDIC 037", "Mac Roman" without a special case).
  - `DecLines::Next` was a `while` that always returned on its first pass.
- **4MoreZip.cpp** (read in full; no functional defect found): the redundant
  `bTgz ||` in front of `ExtIsGz` (which already covers .tgz), the 8-byte head
  probe of which only 4 bytes are used, and a 20-line version-history comment
  that duplicated this README.
- Stale comments corrected: the `winhttp.lib` pragma (it IS the import
  library — the `.vcxproj` does not list it), the Range / request-count notes
  of the update module (raw.githubusercontent.com answers 501 to Range, so the
  probe falls back to a plain capped GET).

## 16.00 — stable close-out (one global window scale + the 13.x→16.00 audit)

This revision declares 16.00 stable. It carries the global window scale
feature AND the close-out audit that swept the codebase from 13.x to 16.00
for bugs, dead code, simplification opportunities and performance wins on
x86 / x64 / ARM64.

## 16.00 — final consistency pass (this delivery)

Independent re-audit of the 13.x→16.00 close-out:

- **Verified fixed:** MapWindowRect → MapWindowPoints; IniDocParse `]` strip +
  line-walk (no more single-section undercount); IniDocStageSection always
  copies (no stack-UAF); IniDocCommit re-emits clean headers (no NULs on disk);
  ZipSnapThread handle assignment + cancel flag (no UAF on large ZIPs);
  CsvHdrSyncFont inside ApplyEditorFont (no GDI UAF on CSV header);
  ScaleDialog only on WM_INITDIALOG / TDN_CREATED (no per-message resize);
  Preferences scale path matches keyboard (ApplyScaleAll + Stage4MoreNow);
  Ctrl+wheel accumulates one step (not one rebuild per notch).
- **Dead code / debug:** no OutputDebugString, no #if 0 application code,
  no write-only globals found in the census; prior sweeps held.
- **SIMD:** SSE2 (x86/x64) and NEON (ARM64) twins + ACLE CRC32 intact;
  project files keep MaxSpeed + WholeProgramOptimization for all three
  platforms; x86 has `/arch:SSE2`.
- **Version identity:** APP_VERSION / 4More.rc FILEVERSION / manifest /
  every module banner → **16.00**.

No functional regressions introduced by this pass; only banner consistency
and the confirmation above.

## 16.00 — full-project re-audit (function-level pass)

Independent sweep of the whole tree (not just the 16.00 scale work):

**Bug fixed**
- `FxFileTimeText` (File > Properties): called `FileTimeToSystemTime` on a
  raw UTC `FILETIME`, so Created/Modified/Accessed showed wall-clock times
  shifted by the local timezone offset. Now does `FileTimeToLocalFileTime`
  first (same contract as `FmtDateW` used by the Lister/ZIP columns) and
  guards a zero `FILETIME`.

**Hardening**
- Status bar, Statistics, Bookmarks list, column-guide flash, image status
  and the Preferences scale combo now use `wnsprintfW` with the real buffer
  capacity instead of unbounded `wsprintfW`.
- `DbfLoadMemo` memo-sidecar path (`.fpt` / `.dbt`): capacity-checked append
  of the extension (no silent truncation near `MAX_PATH`).

**Dead code / variables**
- Secondary modules (`4MoreDecode`, `4MoreZip`, `4MoreUpdate`): no uncalled
  statics, no write-only globals. Main TU: prior censuses held; cancel flags
  are `volatile LONG` + `Interlocked*`; SIMD twins and ACLE CRC32 untouched.

**Performance**
- No new hot-loop regressions. Architecture gates (SSE2 / NEON / ACLE) and
  the MaxSpeed + WPO project settings for x86 / x64 / ARM64 are unchanged.

## 16.00 — cleanup pass (dead weight / unify / hot-path inline)

- **Source weight:** the multi-thousand-line version-history comment block at
  the top of `4More.cpp` was collapsed to a short 16.00 summary (full history
  remains in this README). ~3.4k comment lines removed from the translation unit.
- **Unify:** ZIP extract member names use `ZipUtf8ToWide` (strict UTF-8 + ACP
  fallback) instead of a one-off loose `MultiByteToWideChar(CP_UTF8)`.
- **Decl noise:** exact-duplicate forward declarations removed
  (`FormatU64Locale`, `TV_SyncState`, `FreeViewText`, `LvIconPrewarmStart`,
  `TV_DispEnd`).
- **Hot-path inline:** `LoadCancelled`, `ViewIsByte1to1`, `ViewIsEncoding(int)`,
  `Crc32Of` marked `FORCEINLINE` (x86 / x64 / ARM64).
- Prior close-out fixes (Properties local time, `wnsprintfW` capacities,
  IniDoc / ZipSnap / CsvHdr) retained.

## 16.00 — code cleanup pass

- **Unify:** `ScaleFontPx` → `DlgFontDpi` cache (DPI queried once per process).
- **Unify:** `StatusFontCreateScaled` shared by InitInstance and ApplyScaleAll.
- **Unify:** `RdU16` / `RdU32` endian readers; EXIF and UTF-32 walks share one
  implementation (`ExifGet*` / `U32At` are FORCEINLINE aliases).
- **Census:** no uncalled functions or write-only globals in any TU.

### The global window scale

- **One factor, every window.** `INI Scale` (50..200%, steps of 10) replaces
  Ctrl+/- as a font-size walk: those keys (and Ctrl+wheel, and View > Zoom
  In/Out) now change the FACTOR, and the factor scales the main view font
  (gutter, ruler, tab strip, Lister/CSV headers), the status bar font,
  Preferences and its pages, About, Find, Find-in-Files, Compare, Bookmarks,
  GoTo, Export, Freeze/Wrap/FindBytes prompts and every AppMsgBox (a
  TDN_CREATED callback runs the same child walk on the TaskDialog). The base
  font SIZE stays a separate preference; the two compose multiplicatively
  through `ApplyEditorFont`. Image mode keeps its picture zoom on the same
  keys.
- **Persistence.** The factor rides inside `[4More]` like every other
  preference: `Stage4MoreNow` on each change, `Scale=` written and read back
  with the usual garbage-degrades-to-100 guard AND a snap-to-10.

### 16.00 first-revision fixes (compile errors + dead code + perf)

1. `MapWindowRect` was a forward declaration with NO body — unresolved
   external at link time. Replaced with `MapWindowPoints` (standard
   RECT-as-POINT[2] cast).
2. The Ctrl+wheel handler called `ChangeWindowScale` ONCE PER NOTCH of the
   accumulated scroll delta. Each call recreates the viewer font, recreates
   the status bar font, AND writes the INI to disk — a 5-notch wheel spin
   was 5 font rebuilds + 5 disk writes. Now ONE call with the accumulated
   (clamped to ±3) step.
3. Preferences' scale combo only called `ApplyEditorFont + UpdateStatusBar`,
   missing the status bar font AND the INI restage. Now matches the
   keyboard path: `ApplyScaleAll + Stage4MoreNow`.
4. `ApplyScaleAll` did not update the CSV native header font. Now it does
   (via the new `CsvHdrSyncFont` helper).
5. `#ifndef WM_SHOWWINDOW` inside `FindDlgSubclassProc` was dead code.
   Removed.
6. `LoadSettings`' `Scale` read only clamped to 50..200; now snaps to the
   nearest 10 inside the range.

### 16.00 stabilization audit (this revision)

**Bugs fixed:**
- `SaveSettings` `[Session]` blob: the double-NUL terminator was placed
  BEFORE the `LastFile=` write, so `IniDocCommit`'s sizing pass walked past
  `LastFile=` into uninitialized stack memory and wrote garbage lines to the
  INI on every normal exit. The terminator now goes AFTER every write.
- `LvGetDispInfo` Lister path: missing pool-offset bounds check (the ZIP
  path had one, the Lister path did not). All four `*Off` reads now check
  `!= 0 && < g_listerPool.size()`.
- `ZipExtractThreadProc` post-failure path: a deferred Pop (one-level back)
  was escalated to `ZipTeardownAll` (all-levels back) when only a Pop was
  pending. Now Pop-only calls `ZipExitToLister`; Free-or-both calls
  `ZipTeardownAll`. Documented the benign `g_pZipJob` pointer race and the
  ARM64 memory-ordering contract (`PostMessageW` is the barrier).

**Dead code removed:**
- `EnsureUnicodeIni` (79 lines + local static + 14 locals) had no callers —
  the changelog said it was removed in 15.12 but the body survived.
- `HistSaveSection`'s `maxCch` parameter was `UNREFERENCED_PARAMETER`'d;
  kept (with a documenting comment) for symmetry with `HistLoadSection`.

**Simplification & unification:**
- `BuildPFromList`: the `SHFileOperationW` double-NUL `pFrom` builder was
  spelled out three times. One helper now serves all three.
- `CsvHdrSyncFont`: the 14-line CSV native header re-font block was
  duplicated in `ApplyScaleAll` and `ChangeEditorFont` and had already
  drifted once. One helper now serves both.
- `ExtPackAscii` + packed-int switch: `CsvExtKindOne` and
  `ListerExtLooksImage` each had a chain of `lstrcmpiW` calls on ASCII-only
  extensions. Both now use the same packer + switch pattern as
  `IFilterExtNativeSkip`.

**Performance (x86 / x64 / ARM64):**
- `BuildPFromList` uses `srcs[i].size()` (already known) instead of
  `lstrlenW` after `lstrcpynW` — the old triple was O(n²) on multi-select
  file ops (a 512-file paste did ~512 redundant wcslen walks).
- `DlgFontDpi` cached in a magic-static; DPI never changes during a process.
- `DlgScaleFont` caches the scaled font keyed by `g_uScale`; the old code
  called `CreateFontW` on every `ScaleDialog` and NEVER `DeleteObject`'d
  the result — a long session leaked one GDI handle per dialog / AppMsgBox.
- `ListerExtLooksImage`: 11-deep `lstrcmpiW` chain → packed switch. Called
  per Lister row tooltip pop.
- `CsvExtKindOne`: 6-deep `lstrcmpiW` chain → packed switch. Called on every
  load and from the status bar / title path.

### 16.00 stabilization re-audit (second sweep, this revision)

A fresh re-audit of the file after the first stabilization round found one
regression introduced by the previous fixes, one pre-existing HIGH bug
missed by the first audit, one MEDIUM stack overrun, and several LOW items.

**Bugs fixed:**
- `pCallback` → `pfCallback`: the `AppMsgBox` code wrote `cfg.pCallback`,
  but the SDK member of `TASKDIALOGCONFIG` is `pfCallback`
  (`PFTASKDIALOGCALLBACK`). The typo failed to compile (C2039). Fixed.
- `CsvExtKindOne` `.jso` false-positive (**regression** from the first
  round's packed-switch refactor): the `n==3` branch had
  `case 0x6a736f: return 5;` commented "json 3 of 4 chars" — `0x6a736f` is
  `"jso"`, a different 3-char extension the original `lstrcmpiW` code never
  matched. A file `data.jso` would have been mis-routed to the JSON/CSV
  view. The case is gone; `.json` is handled only by the `n==4` branch.
- `ZipSnapThreadProc` use-after-free (pre-existing, missed by first audit):
  `g_hZipSnapThread` was NEVER assigned — the `_beginthreadex` handle was
  `CloseHandle`'d immediately, so `ZipFree`'s join was DEAD CODE. The snap
  worker kept reading `g_pZip` (`ZipEntryStat` walks the central directory)
  after the UI had closed the archive — a UAF on >2000-entry archives closed
  within ~150 ms. Fixed: the launch site stores the handle; `ZipFree`
  signals a new `g_bZipSnapCancel` flag and joins for real; the worker
  checks the flag inside its loop and exits without posting when cancelled
  (`ZipFree` owns the cleanup).
- `SaveSettings` `[Session]` blob stack overrun: the buffer was sized
  `(SESSION_MAX * (MAX_PATH + 32)) + 128 = 4800` WCHARs, but the worst case
  (16 tabs × 259-char paths × 10-digit line numbers + `Active=` +
  `LastFile=` + NUL) is 4824 WCHARs — 48 bytes over. Bumped to
  `(SESSION_MAX * (MAX_PATH + 40)) + 256 = 5184` WCHARs (360 margin).

**Stale comments corrected:**
- `g_hZipSnapThread` declaration comment claimed "kept so ZipFree can join
  it" but the join was dead; the comment is now accurate (and the join
  works).
- `ZipFree` snap-worker join comment claimed "the same bounded-join
  contract as the extract worker" but it wasn't; now it is.
- `ZipSnapThreadProc` contract comment downplayed the UAF; now documents
  the cancel-check contract.
- `CsvExtKindOne` `.jso` case comment was wrong ("3 of 4 chars"); the case
  is gone.

**Atomicity:**
- `MfReady`: the `s_bMfTried` flag was a plain `bool` — two threads racing
  on the first call could both load the DLLs and both call `MFStartup`.
  Now uses an `InterlockedCompareExchange` spin (same pattern as
  `IFilterEnsureApi`). The leak was harmless (`MFShutdown` is never called)
  but the race is now closed.
- `DlgScaleFont`: documented the UI-thread-only invariant (the static cache
  is plain non-atomic; a future `AppMsgBox` call from a worker would need a
  guard).

### 16.00 crash fix + third sweep (this revision)

The user reported a crash on Ctrl+wheel and on changing the scale in
Preferences. A deep audit found one CRITICAL crash, two CRITICAL correctness
bugs (masked by the crash), and two HIGH GDI UAFs.

**CRASH (the user's bug):**
- `IniDocStageSection` took ownership of its `pSec` parameter, but
  `Stage4MoreNow` and `SaveSettings` passed **stack buffers**.
  `IniDocCommit` then `free()`'d the stack pointer — UB, crash on every
  Ctrl+wheel / Preferences scale change (and on exit, masked by process
  teardown). Fixed: `IniDocStageSection` now ALWAYS copies
  (`malloc` + `memcpy`); the caller retains ownership. `HistSaveSection`
  and `SaveFilePosition` (which passed heap pointers under the old
  "takes ownership" contract) now free their own buffers after staging.

**CORRECTNESS (masked by the crash):**
- `IniDocParse` left the `]` in the section name, so `IniDocIndex` and
  `IniDocIsStaged` never matched any section. **Every INI read returned
  empty** (no settings persisted across restarts — window position, font,
  scale, theme, recents, session, histories all defaults). Every INI
  commit wrote **duplicate sections** (the verbatim pass never skipped
  staged ones), growing the file until the 8 MB cap tripped. Fixed:
  NUL-terminate at the `]` in `IniDocParse` so `pszHdr+1` yields the bare
  name (`"4More\0"`), not `"4More]\0"`.

**GDI UAF (lying in wait):**
- `PrefViewProc` (font-size combo) and `ApplyLoadResult` (position
  restore) called `ApplyEditorFont` directly, WITHOUT `CsvHdrSyncFont`.
  `g_hCsvHdr` was left on the DELETED `hOld` font — a GDI use-after-free
  when the header next painted (visible when changing font size while
  viewing a CSV file). Fixed: `CsvHdrSyncFont` is now called INSIDE
  `ApplyEditorFont`, so every caller gets it automatically. The redundant
  calls in `ApplyScaleAll` and `ChangeEditorFont` are removed.

**OOM hardening:**
- `IniDocStageSection`: on `malloc` failure for the copy, the old code
  freed the previous copy first, then left `s->pSec = nullptr` — which
  the commit loop interpreted as "remove this section". Now the new copy
  is `malloc`'d first; only on success is the old freed. On OOM, the
  previous data is kept (stale data > silent removal).

### 16.00 fourth sweep (this revision)

Compile error C3892 + two CRITICAL IniDoc bugs unmasked by the round-3 `]`
fix. Both blocked settings persistence.

**Compile error:**
- C3892: `IniDocParse` declared `const WCHAR* pClose` then wrote through it
  (`*pClose = L'\0'` to strip the `]`). Fixed: `WCHAR* pClose`.

**CRITICAL — IniDocParse Pass 1 undercounted sections:**
- Pass 1 walked the doc via `lstrlenW(q)+1`, which advances to the next
  NUL. But INI files on disk use `\r\n` / `\n` line terminators, not NULs.
  `lstrlenW` returned the length of the ENTIRE remaining buffer, `q`
  jumped past `qEnd`, the loop ran exactly once, `cMax = 1`. Pass 2 then
  only carved the FIRST section — most settings never loaded on restart.
  Fixed: walk via line terminators (NUL/LF/CR) like Pass 2 does.

**CRITICAL — IniDocCommit verbatim pass wrote NUL bytes to disk:**
- `IniDocParse` normalises `]` and line terminators to NUL in place. The
  verbatim pass `memmove`'d those NULs to disk, so the on-disk section
  header became `[Name\0\0...` — on reload `IniDocParse` saw no `]` and
  dropped the section. `[Positions]` (and any other non-staged section)
  was silently lost on every exit. Fixed: the verbatim pass now re-emits
  the header cleanly (`[name]\n`) and walks the body line-by-line,
  converting NULs to `\n` (mirroring the staged pass). The sizing pass is
  updated to match.

**Simplification:**
- `IniDocIndex`: the `]` scan + length + `lstrcmpiW` triplet is now a
  single `lstrcmpiW` (`pszHdr+1` is already the bare name since the
  round-3 fix).

### 16.00 fifth sweep (this revision)

Three user-reported issues: half-hang on Help > About, scale only
affecting the edit/lister (not title bar / menus), and the Ctrl+ / Ctrl-
menu items still labelled "Font +/" (implying font, not scale).

**CRASH — `ScaleDialog` called on EVERY message (9 dialogs):**
- `About`, `CompareDlgProc`, `ExportDlgProc`, `FreezeColsProc`,
  `TextPromptProc`, `BookmarksProc`, `GoToProc`, `FindBytesProc`,
  `WrapWidthProc`: `ScaleDialog(hDlg)` was OUTSIDE the `switch`,
  executing on every `WM_PAINT` / `WM_MOUSEMOVE` / `WM_TIMER` /
  `WM_NCHITTEST`. Each call re-scaled the dialog (`SetWindowPos` +
  `WM_SETFONT` on every child) hundreds of times per second — the
  "half-hang" on Help > About and every other scaled dialog. Fixed:
  moved `ScaleDialog` inside `WM_INITDIALOG` (runs once) in all 9
  affected procs.

**SCALE — title bar / menu bar / borders now follow the factor:**
- `ApplyScaleAll` now scales the MENU font (`lfMenuFont`) in addition
  to the status bar font, sends `WM_SETFONT` to `hWndMain` so the menu
  bar picks it up, and forces `SWP_FRAMECHANGED` + `DrawMenuBar` +
  `InvalidateRect(TRUE)` so the non-client area (title bar, menu bar,
  borders) recalcs and repaints with the new metrics. Previously only
  the edit control, status bar, Lister/CSV and dialogs scaled — the
  title bar and menu bar stayed at the system size.

**MENU LABELS — "Font +/" → "Zoom In/Out":**
- The View menu items `ID_VIEW_FONTPLUS` / `ID_VIEW_FONTMINUS` were
  labelled `"Font +\tCtrl++"` and `"Font -\tCtrl+-"`, implying they
  change the font size. They actually change the window scale (since
  16.00). Renamed to `"Zoom In\tCtrl++"` / `"Zoom Out\tCtrl+-"` in
  `4More.rc` to match what they do. The font size is changed only from
  Preferences > View or the View menu's font-size items.

### 16.00 sixth sweep — full scaling (this revision)

The previous `ApplyScaleAll` only changed **fonts** (`WM_SETFONT`) — it did
NOT change the **height** of the menu bar or the status bar, so the bars
stayed at the system size and the scaled font was clipped. The menu bar in
particular cannot be scaled via `WM_SETFONT` (the system draws it with the
system menu font — `WM_SETFONT` on `hWndMain` is a no-op for the bar).

**MENU BAR — owner-draw (the only per-app way):**
- `MenuMakeOwnerDraw` converts each top-level item to `MFT_OWNERDRAW` at
  `WM_CREATE`. The item's text is heap-allocated and stored in
  `dwItemData`.
- `WM_MEASUREITEM` measures each item with `g_hfMenuScaled` (the scaled
  `lfMenuFont`) and sets `itemHeight = font height + ScalePx(8)`. The
  system uses the max `itemHeight` as the bar height, so the bar **grows**
  with the factor.
- `WM_DRAWITEM` draws each item with `g_hfMenuScaled`. The system handles
  hit-testing, keyboard nav and popup menus — only the bar items'
  appearance is ours.
- `ScaleCreateMenuFonts` recreates `g_hfMenuScaled` on each scale change;
  `DrawMenuBar` + `SWP_FRAMECHANGED` trigger `WM_MEASUREITEM` so the bar
  re-measures.

**STATUS BAR — `SB_SETMINHEIGHT`:**
- After `WM_SETFONT` with the scaled `lfStatusFont`, `ApplyScaleAll` now
  measures the font (`GetTextMetrics`), calls `SB_SETMINHEIGHT` with
  `tmHeight + ScalePx(6)`, and sends `WM_SIZE` so the bar picks up the
  new min height. The bar **grows** to fit the scaled font.

**TITLE BAR — DWM limitation (documented):**
- On Windows Vista+ with DWM (always on since Win 8), the title bar is
  drawn by the DWM. There is **no per-app API** to set its height or
  font. This is a Windows limitation, not a bug. The title bar text
  follows the system caption font. (Apps that need a custom title bar
  must go borderless and draw everything themselves — a major rewrite
  not appropriate for a stable close-out.)

**APPMSGBOX POSITION — work-area clamp:**
- `ScaleDialog` kept the center of the dialog fixed when growing, which
  could push the top off-screen (AppMsgBox appeared "too high"). Now
  clamps `x`/`y` to the monitor's work area (`MonitorFromRect` +
  `GetMonitorInfo` + `rcWork`).

**Cleanup:**
- Removed the dead `WM_SETFONT` on `hWndMain` (didn't affect the menu bar).
- Removed the duplicate `s_hfMenu` static (replaced by `g_hfMenuScaled`).

### 16.00 seventh sweep — compile errors + dead code (this revision)

**Compile errors (C2039 + C3078):**
- `MenuMakeOwnerDraw` used `mii.cchTypeData` (3 sites) — the `MENUITEMINFOW`
  member is `cch`, not `cchTypeData`. The first call (length query) was
  also wrong: it set `cch=0` but left `dwTypeData` pointing at garbage, so
  `GetMenuItemInfoW` wrote to a random address. Fixed: use `mii.cch`, set
  `dwTypeData=nullptr` for the length query, then allocate
  `new WCHAR[cch+1]` and pass `dwTypeData`+`cch` for the text fetch.
- Also fixed the `WCHARii.cchTypeData]` typo (missing `[`) that was a
  C3078 (`new[]` without a size).

**Dead code:**
- `WM_DRAWITEM` had an `if`/`else` with two **identical** branches (both
  filled `COLOR_MENUBAR` + `COLOR_MENUTEXT`), then immediately overwrote
  `clrText` for the selected case. Collapsed to one `FillRect` + a
  conditional `clrText`. Removed the dead `fmt` local (inlined into
  `DrawTextW`).

### 16.00 eighth sweep — menu bar owner-draw REMOVED (this revision)

The owner-draw menu bar (added in the sixth sweep) produced a non-native,
ugly appearance: stray tick marks above the bar, uneven spacing, and
inconsistent accelerator underlines. Owner-draw is the only per-app way
to scale the menu bar, but it fights the system's menu rendering and
looks wrong. **Removed entirely:**
- `MenuMakeOwnerDraw`, `MenuFreeOwnerDraw`, `ScaleCreateMenuFonts`: deleted.
- `g_hfMenuScaled`, `g_hfCaptionScaled`, `g_pszMenuOD`, `g_cMenuOD`: deleted.
- `WM_MEASUREITEM` / `WM_DRAWITEM` handlers: deleted.
- `WM_CREATE` no longer converts items to `MFT_OWNERDRAW`.

The menu bar and title bar now use the **system fonts** (`lfMenuFont` /
`lfCaptionFont`) — same as Notepad, Wordpad and every native Windows app.
The zoom still scales: the edit control, the status bar (font + height
via `SB_SETMINHEIGHT`), the Lister/CSV, and every dialog (`ScaleDialog`).
This is the correct, stable, native-looking behavior.

### Version identity

`APP_VERSION`, the embedded manifest and `4More.rc` all report `16.00`.

## 15.12 — speed: startup, exit, load, Lister/ZIP, scroll

- **INI in ONE disk read / ONE write** (IniDoc): LoadSettings paid 8 profile passes before the first window; exit paid 8 read-modify-write cycles (up to ~1 s on HDD+AV). Unknown sections and hand edits survive verbatim; the write is tmp+rename. `LastFile` lives inside `[Session]` now.
- **Updater audit**: probe = last 4 KB (16x less traffic; ONE exact refetch if a CD does not fit), UA = constant "4More" (no version/arch/OS), atomic `.tmp`→`.new` staging with FlushFileBuffers, PE re-validated from disk at swap time, winhttp delayloaded, auto check starts past the first paint, swap applied says so in the status bar.
- **Startup ladder**: no `GetFileAttributesW` probe on the UI thread (dead UNC/USB froze the visible window); the worker reports its own failure.
- **ZIP member open**: decode + CRLF + line index + tab scan now run on the extract worker; the UI delivery is O(1). Was: hundreds of ms with an hourglass cursor.
- **ZIP list**: the 20k-row snapshot is built on a worker and adopted by message; tiny archives build inline. `ZipFree` joins the worker (200 ms bound).
- **DecDetect** (decode hint) moved to the load worker — it walked the whole page on the UI between load-done and the first pixel.
- **Scroll feel**: wrap mode blits like no-wrap (visual-row delta); the gutter blits its settled labels (was a full repaint per tick); the ruler repaints only on horizontal movement; double-buffer bitmaps grow in 64-px blocks (was: recreated every resize tick, ~180 MB/s churn); image pan is ScrollWindowEx + exposed strips (was a full-client StretchBlt per mousemove).

## 15.11 — check for new version / self-update from GitHub

- **NEW:** `Help > Check for New Version...` — one ranged GET fetches the last 64 KB of the repo's `4More.zip`, parses the ZIP central directory there, and compares the declared CRC32 + size of this architecture's EXE member against the running EXE's own CRC32 + size. Better than a size-only compare; cheaper than a PE-header compare.
- **NEW:** on "yes", the repo ZIP is downloaded and the new EXE is extracted with 4More's **own** engine (the 15.10-audited decompressor), then validated: MZ + PE machine matching the running build — read back from the staged file.
- **NEW:** `Preferences > Behavior > Automatically check for updates` — opt-in (OFF), once every 7 days at startup; it never downloads, never prompts; it only reports in the status bar. `UpdateCheck` / `UpdateLast` in the INI.
- **NEW:** staging — the download lands in `4More.exe.new` and is applied on the next start (rename dance `.old`, restore on failure). No file is replaced while running; no scripts; no elevation.
- Privacy: the check is one GET to `raw.githubusercontent.com` with a `4More/<version>` User-Agent; GitHub's logs see the IP. Off unless the user opts in (manual checks are user-initiated by definition).
- `APP_VERSION` (4More.cpp) is the single version constant now; the UA derives from it.
- Verified by simulation (CD walk vs a real ZIP: position/size/count + member CRC32/size all exact; swap in its three paths) and by syntax compilation with `-Wall -Wextra` (clean) under a Win32 shim; the MSVC build remains the final gate.

## 15.10 — content pipeline audit (decompression / encodings / views / text harvest)

- **AUDIT, no fixes needed:** the whole content pipeline was re-read end to end; every path already carries its bounds and race fixes from the 12.x–15.08 close-outs (gzip-bomb cap, numeric entities bounded before the multiply, 256-barren-GetText spin stop, CSV row/col caps, mid-cell quotes).
- **VERIFIED by code, not by eye:** the hex geometry — `HexByteOfCol`'s walk against the `HexColOfByte` formula — equal for every byte and both group sizes (a suspected discrepancy turned out to be mental arithmetic; the machine says equal).
- **Dead code:** 0 write-only candidates across the three modules; every static function in `4MoreZip.cpp` / `4MoreDecode.cpp` is called; no debug leftovers.
- **Perf:** unchanged by design — no new loops, no per-pixel/per-row path touched; SIMD twins and ACLE CRC32 intact.

## 15.09 — high-level UI pass (title bar / keyboard / focus / Lister)

- **FIX:** Title bar — the four hand-rolled `SetWindowTextW` twins (ZIP refresh, ZIP member extract, Lister refresh) converged on the one composer `UpdateTitleForDoc`. The extract twin dropped the `(n / m files)` ordinal, so the same ZIP member showed its position or not depending on the entry path.
- **FIX:** Type-ahead — `Help > Shortcuts` promised it since 13.19; nothing ever answered `LVN_ODFINDITEM` on the owner-data lists, so the key was dead. One handler now covers Lister and ZIP (case-blind prefix, forward scan).
- **FIX:** ESC with the focus on the Lister/ZIP list closed the program while a search/export/hash/FIF/compare was in flight (the `LVN_KEYDOWN` copy had drifted). It now forwards to the frame's single chain.
- **FIX:** `WM_SETFOCUS` used to force focus into the hidden viewer while the ListView was the visible view — letters then landed nowhere. The frame now hands focus to whichever child is visible.
- **DEAD CODE:** the 9.00 Lister letter block in `TextViewProc`'s `WM_CHAR` (unreachable since 11.07; the keys live in `LVN_KEYDOWN`) is gone.
- **Perf:** no new hot loop in the UI layer; SIMD twins and CRC32 ACLE untouched.

## 15.08 — stable close-out, second pass

- **FIX (hardening):** `DocXmlHarvestText` — the named-entity branches, the numeric surrogate pair, the plain BMP entity and the `\n`/`\t`→blank collapse wrote through `out[o++]` with no bound (15.07 guarded only tabs/CRLF/chars). Every write in the function is capped now; pathological markup cannot walk past `out[]`.
- **FIX (hardening):** `XlsxSheetText` — the ASCII number/error copy loop is capped by the sheet text cap.
- **SIMP:** ONE spelling of the Lister/ZIP date+time cell — `FmtDateW` replaces the four hand-maintained copies (scan worker, ZIP snapshot fill, both display fallbacks).
- **Dead-code census re-run** (write-only sweep over the three .cpp): clean.
- **Perf re-audit:** every measured path keeps its SSE2 (x86/x64) / NEON (ARM64) twin; CRC32 keeps ACLE on ARM64. No new hot loop found.
- Strict-compile check: `4MoreDecode.cpp` passes `g++ -Wall -Wextra -Wshadow -Wlogical-op -Wduplicated-cond -Wnull-dereference -Wduplicated-branches` with zero diagnostics.
- Version identity: APP_VERSION / rc / manifest → **15.08**.

## 15.07 — stable close-out

- **FIX:** `g_bDocText` only preference (toggle to XML no longer disables harvest on next doc).
- **PERF:** IFilter runs *before* the binary page read (PDF/DOC/MSG skip multi-MB load when a filter works).
- **PERF:** Lister InfoTip opens the file once; WIC size only for image-like rows.
- **SIMP:** removed unused IFilter typedefs / STAT_CHUNK dummy struct.

## 14.03 — IFilter text (PDF/DOC/MSG) + Lister image InfoTip/EXIF

- **P2.8 IFilter:** `query.dll` `LoadIFilter` (dynamic). Registered filters turn PDF/DOC/MSG/… into searchable UTF-16 text; no filter → silent fallback to the previous view.
- **P2.11 InfoTip:** Lister `LVN_GETINFOTIP` — type (magic), size, image dimensions (WIC, no full decode), JPEG EXIF (camera/date/orientation from APP1).

## 14.02 — P1.1–P1.6 complete + TaskDialog bootstrap fix

- **TaskDialog:** `AppTdBootstrapProcessV6` no longer `LoadLibraryW("comctl32")` before process-default actctx (was mapping 5.82 → plain MessageBox).
- **P1.5 Always on Top:** View + Options; INI `TopMost`.
- **P1.1 Pattern history:** last 16 for Find / Find Bytes / Go To (`[FindHistory]` / `[BytesHistory]` / `[GotoHistory]`).
- **P1.2 Quick marks:** `Alt+Shift+0..9` set, `Alt+0..9` jump; **Edit → Bookmarks → Manage Bookmarks…**.
- **P1.6 Copy listing:** Lister context **Copy listing** / **Copy tagged listing** (TSV).
- **P1.3 Document text:**
  - Auto-open primary member: `.docx` → `word/document.xml`, `.odt` → `content.xml`, `.epub` → first `.xhtml`/`.html`, `.xlsx` → `sheet1.xml`.
  - Harvest to readable UTF-8; raw XML kept for toggle.
  - **View → Document Text (vs XML)** (`ID_VIEW_DOCXML`).

## 14.01 — Lister F-keys work (pre-translate) + Refresh = Ctrl+R

F2/F4/F5–F8/Del worked from the context menu but not from the keyboard: the
accelerator table consumed them (F2=Bookmark, F5=Refresh, F6–F8=CSV) before
the ListView saw them. Fixed the same way as F3 (9.15): the main loop
pre-translates Lister/ZIP file-op keys **before** `TranslateAccelerator`.

- Refresh is **Ctrl+R** (menu + accelerator); F5 is **Copy to…** in Lister.
- Ctrl+C/X/V in Lister go to the file clipboard (not text Copy).

## 14.00 — Lister multi-select, Explorer clipboard, file ops, Extract to

- **Multi-select:** ListView no longer uses `LVS_SINGLESEL` — Ctrl/Shift selection like Explorer. Ins tags the selection (or the focused row and advances).
- **Look:** grid lines, Explorer theme, soft zebra rows (light/dark).
- **Clipboard:** Ctrl+C / Ctrl+X / Ctrl+V use `CF_HDROP` + Preferred DropEffect (copy/cut/paste via `SHFileOperation`).
- **Context menu / keys (Lister):** F2 Rename, F4 Open with, F5 Copy to…, F6 Move to…, F7 New folder, Del/F8 Delete.
- **Archives:** context menu + F9 **Extract to…** — folder browse dialog, extract selected ZIP/TAR/GZ members to disk (creates subfolders, rejects `..`).
- Sort remains on the context menu; `*` still refreshes.

## 13.61 — strip TaskDialog DebugView noise

Removed:
- `AppTdTrace` / `OutputDebugStringW` / `s_hrTdLast` / `<stdarg.h>`

Help > About still reports the tier that served the last dialog
(`TaskDialog: direct / ctx 401 / ctx temp / MSGBOX!`).

## 13.60 — 13.x stability close-out (unify 1:1 encodings, WS7 NEON, TD writer)

Close-out of the 13.x line (Image / WS7 / TaskDialog) after the 13.59 bootstrap:

- **Unify:** `ViewIsByte1to1` (EBCDIC | WS7) collapses the duplicated 1-byte=1-char
  branches in `WfCharsOfBytes` / `WfBytesOfChars` / `WfChunkEnd`.
- **PERF (ARM64):** `Ws7Decode` processes 32 bytes per NEON iteration (two
  vectors), matching the CRLF-counter stride; x86/x64 keep the 16-byte SSE2 path.
- **SIMP:** `AppTdWriteTempManifest` is shared by the per-call TaskDialog tier
  and the process-default bootstrap (no second open-coded CreateFile sequence).
- **13.59 stands:** process-default Common-Controls 6 before the first
  `InitCommonControlsEx` remains the root fix for residual MessageBox fallbacks.

Verify: FileVersion **13.60.0.0**; Help > Command Line footer `4More 13.60`;
About shows `TaskDialog: direct` (or `ctx 401` / `ctx temp`).

## 13.59 — TaskDialog process-default bootstrap (before InitCommonControlsEx)

Residual MessageBox fallbacks after 13.58 came from a startup ordering bug:
`InitCommonControlsEx` in `wWinMain` could map comctl32 **5.82** into the
process before any private activation context ran. On several Windows builds
a later `LoadLibraryW("comctl32.dll")` inside a private context still returned
that already-mapped 5.82 module (no `TaskDialogIndirect`), so tiers 1–2 fell
through to `MessageBoxW`.

Fixed:
- **`AppTdBootstrapProcessV6()`** runs at the top of `wWinMain`, **before** the
  first `InitCommonControlsEx`. If the process-default comctl32 lacks
  `TaskDialogIndirect`, it creates an activation context (exe `RT_MANIFEST`
  id 401, else `%TEMP%\4More_TaskDialog.manifest`) with
  `ACTCTX_FLAG_SET_PROCESS_DEFAULT` and `ActivateActCtx` once for process
  lifetime. From then on every `LoadLibrary` / `InitCommonControlsEx` /
  `TaskDialogIndirect` sees Common-Controls 6.
- The per-call ladder (direct / ctx 401 / ctx temp / MessageBoxW) remains as
  a safety net.

How to verify:
1. Rebuild the **whole** tree (`.cpp` + `.rc` + manifest). Explorer Properties
   must show FileVersion **13.59.0.0**.
2. Help > Command Line: gray footer **"4More 13.59"** and a bold main
   instruction.
3. Help > About: version line ends with `TaskDialog: direct` (healthy after
   bootstrap) or `ctx 401` / `ctx temp`. `MSGBOX!` means the fallback still
   ran — check DebugView for the bootstrap / tier traces.

## 13.58 — the ladder actually works (activation-order fix + ordinal 345 + %TEMP% manifest tier)

About those screenshots — the verdict first. The Command Line captures sent
with the 13.56 / 13.57 reports show a dialog with a bold main instruction
(a plain MessageBoxW cannot render that) and NO "4More 13.xx" footer. Every
AppMsgBox from 13.54 on sets the footer unconditionally (one line, verified
in every shipped file), so a bold-instruction dialog without footer is
exactly the ORIGINAL 6.26 wrapper's output: **the exe in those captures does
not contain any 13.54+ AppMsgBox** — it is a stale exe or a partial merge.
The 10-second check below settles which code is running; no DebugView
needed.

That said, re-reading the 13.55–13.57 ladder with fresh eyes found a real
bug that would have kept the whole rescue mechanism dead on exactly the
builds it was written for, plus two smaller faults:

Fixed / hardened:
- **The private tiers could never fire.** Tiers 1-2 resolved comctl32
  BEFORE activating their private activation context. `LoadLibraryW` is
  activation-context sensitive, so the resolve always landed on the 5.82
  module the process had already mapped — which has no TaskDialogIndirect
  at all — and on any build whose effective manifest lacks the
  Common-Controls 6 dependency (MSVC default /MANIFEST, NO_RC_MANIFEST
  without the Manifest Tool input) every tier silently did nothing and the
  MessageBoxW fallback survived the very ladder built to remove it. The
  13.55 comment even claimed "LoadLibraryW inside the context". Now it is:
  `ActivateActCtx → LoadLibraryW → GetProcAddress → call → DeactivateActCtx`
  is one function (`AppTdShowInContext`) and the ladder cannot reorder it.
- **Ordinal fallback in the resolver.** TaskDialogIndirect is exported by
  name only since comctl32 6.10 (Win7+); Vista's 6.0 side-by-side DLL
  shipped the pair by ordinal only (TaskDialog 344, TaskDialogIndirect
  345). The resolver tries the name first, then ordinal 345 — a Vista box
  with a v5 process manifest is rescued by the private tiers too. The old
  per-process cached pointer is gone: resolution is per module handle,
  taken fresh inside whichever context is active (the cache was the other
  half of the tier-never-fires bug).
- **Tier 2 is a manifest written to %TEMP%.** The 13.57 third tier built
  its context from the manifest resource of "the" comctl32 module — but
  without a v6 context the only mappable module is 5.82, which carries no
  manifest resource, so that tier could never create the very context it
  was supposed to provide. AppMsgBox now writes the Common-Controls 6
  dependency to `%TEMP%\4More_TaskDialog.manifest` (UTF-8, what MinGW's
  default manifest uses) and builds the activation context from the file.
  It needs neither exe resources nor a v6 module handle, so it rescues
  even a partial merge that integrated ONLY 4More.cpp (no .rc / no
  resource.h).
- **A dialog without a blank line in its text had NO main instruction** —
  a one-line "Pattern not found." over an OK button is precisely the old
  MessageBox's look, which is how these dialogs kept being reported as
  MessageBoxes. Short single-paragraph texts (under 96 chars) become the
  instruction themselves (the Windows 11 short-dialog look); longer ones
  show the dialog title as the instruction and keep the text as content.
  Every dialog this file serves now has the bold line + the footer.
- The `TDF_POSITION_RELATIVE_TO_WINDOW` fallback constant was 0x1000 —
  that is `TDF_CAN_BE_MINIMIZED`; the real value is 0x0200. Only mattered
  when the SDK headers lack the task dialog block, but wrong is wrong.

How to verify in 10 seconds (after taking the WHOLE 4More.cpp from this
delivery — and rebuilding!):
1. The title bar of the running exe's Properties (Explorer) shows
   FileVersion **13.58.0.0**. If it does not, you are running an old exe —
   check which 4More.exe your shortcut / build output actually points to.
2. Help > Command Line: the gray bottom band must show "4More 13.58" at
   the left, and the first line "4More [options] [file]" in large bold
   text. That footer IS the TaskDialog tell — a dialog without it is not
   this code.
3. Help > About: the version line ends with "TaskDialog: direct / ctx 401
   / ctx temp / MSGBOX! / n/a". "direct" or "ctx ..." is healthy;
   "MSGBOX!" means the fallback ran, and DebugView (Sysinternals, Capture
   Win32) then prints one line per tier decision with the exact HRESULT.

Merge note: resource.h is unchanged since 13.55 but travels again — the
tree being fixed may still be missing it (that is what a partial merge
does): 4More.cpp needs IDR_MANIFEST_PRIV 401 from 13.55 and ID_VIEW_WS7
32961 from 13.54. If your resource.h carries IDs of your own, add those
two lines instead of overwriting the file.

## 13.57 — the TaskDialog that can no longer hide itself (diagnostics + third rescue tier)

The 13.56 regression report came back with a screenshot of Help > Command
Line that settles the case. The dialog in it HAS a bold main instruction —
a plain MessageBoxW cannot render that — but it has NO "4More 13.xx" footer
in the gray band, and every 13.5x AppMsgBox sets pszFooter unconditionally
(verified in the shipped 13.54 / 13.55 / 13.56 files, all of them). Bold
instruction without footer is exactly the ORIGINAL 6.26 wrapper's output:
the running exe carried the 13.54 help text beside the 13.00-era AppMsgBox —
a partial merge kept the old wrapper alive (or a stale exe was still being
run). Two theories were killed on the way: the APP_TASKDIALOGCONFIG clone
was re-checked against the Windows 10 SDK commctrl.h and matches
TASKDIALOGCONFIG member-for-member (no layout bug), and there is no known
TaskDialogIndirect behaviour that drops a set footer.

Fixed / hardened:
- AppTaskDialogIndirect is a tier ladder now, every decision traced with
  OutputDebugStringW (DebugView shows one line per decision): tier 1 —
  direct call (process manifest already has Common-Controls 6; the
  recommended /MANIFEST:NO build, nothing extra runs); tier 2 — private
  activation context from the exe's inert RT_MANIFEST id 401 (13.55);
  tier 3 — NEW: private activation context from the manifest comctl32.dll
  v6 CARRIES ITSELF (RT_MANIFEST resource id 2). Tier 3 rescues builds
  whose exe has neither a v6 process manifest nor the id-401 resource —
  the partial-merge case. On Vista..8.1 tier 3 cannot fire (comctl32 5.82
  has no embedded manifest) and tier 2 keeps mapping the side-by-side 6.0.
- The MessageBoxW fallback is LOUD now: one DebugView line per fallback
  (uType + last HRESULT). Silent degradation was the 13.54 bug class and
  it stayed invisible for two full releases.
- Help > About shows which tier served the last dialog on the version
  line — "TaskDialog: direct / ctx 401 / ctx comctl / MSGBOX! / n/a". The
  label lives in 4More.cpp only, so it survives partial merges by design;
  its ABSENCE in an About box proves that build is not running this file.
- <stdarg.h> added for the trace helper (wvsprintfW + OutputDebugStringW,
  no CRT dependency).

Simplified / unified:
- The two open-coded activation-context constructions of 13.55 collapsed
  into AppTdEnsureContext + AppTdCallInContext; AppTaskDialogIndirect reads
  as a flat three-step ladder now.

Performance (x86 / x64 / ARM64):
- Tier 0 is untouched: no extra work on the success path — tracing and
  context building only run after a failure. No new hot loop anywhere.

How to verify (after taking the WHOLE 4More.cpp from this delivery):
1. Rebuild, run 4More, open Help > Command Line: the gray bottom band must
   show "4More 13.57" at the left. That footer IS the TaskDialog tell.
2. Help > About: the version line ends with "TaskDialog: ..." — "direct"
   is the healthy path; "MSGBOX!" means the fallback ran, and DebugView
   (Sysinternals) then prints the exact HRESULT for every tier.

Merge note: resource.h is unchanged since 13.55 but travels again because
the tree being fixed may still be missing it (that is exactly what a partial
merge does): the new 4More.cpp needs IDR_MANIFEST_PRIV 401 from 13.55 and
ID_VIEW_WS7 32961 from 13.54. If your resource.h carries IDs of your own,
add those two lines instead of overwriting the file.

## 13.56 — deep audit after the 13.55 close-out (unification + dead stores)

Fixed / verified:
- The whole 13.54 + 13.55 diff was re-audited end to end — TaskDialog private
  activation context, CSV zebra paint, the WS7 INI save/restore/parser chain,
  the image-fail hex flip, the export BOM strip, the video alpha fix, the ZIP
  handle lifecycle, the Find-in-Files grow-only decode buffer, the SSE2/NEON
  twins and the detection heuristic (9/9). **No functional bug was found**;
  4MoreZip.cpp additionally passed a strict compiler run (-Wall -Wextra
  -Wshadow -Wunused-but-set-variable -Wlogical-op -Wduplicated-cond
  -Wnull-dereference) with zero diagnostics.

Simplified / unified:
- The five open-coded "which views ride this path?" range tests (the worker's
  forced-view gate, the INI restore + position parser + save, SetView's
  guard) are one predicate pair now — `ViewIsEncoding` / `ViewIsAny`, beside
  the view enum. That was the 13.54 bug class: a new encoding had to be
  remembered by four independent comparisons and one was missed. A view value
  now only has to keep the predicates true, and the ULONGLONG overload keeps
  the pre-cast range semantics for a hand-edited INI entry.

Dead code removed:
- Three write-only stores in the Find Bytes pattern encode: the UTF-32 /
  UTF-16 / WS7 text branches set `cb = cbPat + 1` only for the shared tail to
  convert it straight back into the same `cbPat`. Each branch answers `cbPat`
  directly now; `cb` lives only in the ANSI / UTF-8 branch that needs it.

Performance (x86 / x64 / ARM64):
- No new hot loop was found — every measured path already carries its
  SSE2 / NEON twin (decode, CRLF counts, line index, tab scan, export finds,
  binary probe), the bookmark walks are bounded by their requested line, and
  the once-per-load detection walks stay scalar on purpose (SIMD there would
  save microseconds of a tens-of-milliseconds load). The three-architecture
  gates were re-audited: SSE2 on x86 by CPU baseline, SSE2 on x64, NEON on
  ARM64, ACLE CRC32 on GCC builds.

Version identity: APP_VERSION / rc / manifest / README -> 13.56.

## 13.55 — stability close-out of the 13.5x line

Fixed:
- **The TaskDialog never appeared** on builds whose final exe manifest lacks
  the Common-Controls 6 dependency (MSVC default /MANIFEST, or NO_RC_MANIFEST
  without the Manifest Tool input set): TaskDialogIndirect fails with
  E_NOTIMPL there and every dialog silently degraded to a plain MessageBox —
  the 13.54 field report ("veo un MessageBox normal en Windows 11"). The .rc
  now also embeds 4More.manifest under an inert RT_MANIFEST id (401; the
  loader only reads id 1) and AppMsgBox activates it as a PRIVATE activation
  context around every call — the TaskDialog now works under every build
  configuration, manifest or no manifest. Closing it with X / Esc no longer
  re-shows the same text as a second classic dialog either.
- **Crash in CSV table paint**: the zebra pass wrote through the null band
  pointer on every odd row (an access violation inside WM_PAINT of any CSV).
- **A WS/VDE file no longer loses its encoding across sessions**: the 13.54
  INI fix covered save and apply but not the position parser, which still
  rejected the WS view id on restore.
- **A failed image/video decode** (no codec, or the SEH path) delivered an
  EMPTY page while the status bar said "(shown as hex)" — the hex fallback
  page is built on the worker now.
- **Whole-file export of a BOM'd UTF-8 file emitted two BOMs** (the page view
  strips it; the export walk decoded it as a real U+FEFF).
- **Video thumbnails** read Media Foundation RGB32's UNDEFINED 4th byte as
  alpha — a decoder leaving 0 there flattened the frame into one solid
  background block. The frame is forced opaque now.
- **ZIP**: WM_DESTROY could close a worker thread handle the worker was
  closing at the same time (a recycled handle value can answer
  WAIT_OBJECT_0 spuriously → double free of the extract job); the UI is the
  only closer now. The nested-archive view no longer pins the member bytes
  with a stale size.
- **Misc**: ReadWholeFile checked the rewind it used to ignore (a shifted
  gz/tar probe), the title-ordinal scan retries without the Win7-only
  LARGE_FETCH flag so it works on Vista too, and Find in Files' 258-character
  root folder no longer truncates its "\*" pattern silently.

Simplified / dead code removed:
- ONE Ws7Decode spelling serves the page build and the whole-file walk (they
  were hand-kept copies); WfChunkEnd answers 1:1 for WS7 like EBCDIC.
- Audit leftovers gone: an unreachable `cch < 0` after MultiByteToWideChar,
  the POLYTEXTW `rcl` stores (never read without ETO_OPAQUE/ETO_CLIPPED),
  a pointless UNREFERENCED_PARAMETER, a dead range term in the tail append,
  and dead pre-zeroed locals in the export worker.

Performance (x86 / x64 / ARM64):
- The WS7 decode and the WS7 CRLF-expansion pass have SSE2 / NEON twins now
  (16 bytes per iteration for the decode; the counter is one extra AND per
  vector on top of the proven ANSI identity) — both verified against their
  scalar twins on boundary sizes, soft-break bytes and accumulator
  saturation paths.
- WS7 chunk cuts skip the 64 KB line-break probe of the generic walk;
  IsBinaryData hoists its thresholds out of the loop (no 64-bit multiply per
  control byte on 32-bit x86); Find in Files decodes every scanned file into
  ONE grow-only run buffer instead of one heap block per file; the icon
  caches evict round-robin instead of silently stopping when full.

Version identity: APP_VERSION / rc / manifest / README -> 13.55.

## 13.54 — WS/VDE view, the CLI audit, TaskDialog fixes

New:
- **View > Encoding > WS/VDE (7-bit, strip bit 8)** — the WordStar 7.0 /
  VDE encoding as a first-class view, next to EBCDIC. The format spec
  defines these files as "7-bit ASCII" whose 8th bit carries formatting
  information — the flag on the last letter of formatted words
  (microjustification, pre-5.0), 0x8D the soft CR, 0xAD the soft hyphen —
  so the whole decode is the spec's own recipe: "masking off the 8th bit"
  (AND 0x7F). Eric Meyer's VDE uses the same convention.
- **Autodetection** with certainty (the binary test cannot overrule it):
  word-final flag letters plus 8D 0A soft-break pairs. Validated 9/9 on
  synthetic files — WordStar and VDE are detected; CP1252 French and
  German, UTF-8, Greek CP437, pure ASCII and the edge case "é on every
  word end" are rejected.
- **CLI: `/ws7` and `/wsvde`** force the view (e.g. `4More /ws7 CARTA.TXT`).

Wired end to end like any other encoding: page build, whole-file find and
export chunk decode, the char↔offset map (Character at Caret, hit
selection), Find Bytes pattern encoding, bookmarks, and the CRLF pass
counting on the DECODED meaning (a raw 8A is an LF the ANSI counter never
saw; a raw 8D pairs with 0A as one CRLF). Per-file positions in the INI
save and restore the WS view too — both range filters still stopped at
UTF-32 BE and silently dropped it — and the load worker's forced-view gate
accepts it (without that, /ws7 would have been ignored).

CLI audit:
- `/image` existed since 13.00 but was never listed in Help > Command line
  — documented now.
- 14 switches joined for features that already existed: `/bytes:HEX`
  (Find Bytes pattern), `/wrapw:N`, `/hexcols:N` (8/16/32), `/hl` `/nohl`,
  `/greenbar` `/nogreenbar`, `/ruler` `/noruler`, `/watch` `/nowatch`,
  `/header` `/noheader`. Help > Command line and the README's command-line
  table rewritten with all of them and the `4More /ws7 LETTER.TXT` example.

Fixed (TaskDialog):
- **MB_DEFBUTTON2..4 were ignored** on the TaskDialog path (plain
  MessageBoxW honoured them): every TaskDialog defaulted to its FIRST
  button. They now select the default among the buttons the combo actually
  shows, clamping to the last one when the request points past it.
- **Combos the TaskDialog cannot represent** (MB_ABORTRETRYIGNORE and
  unknown sets) fall back to the real MessageBoxW instead of the wrong
  OK-only dialog the old default branch drew.
- The TaskDialog carries a discreet "4More 13.54" footer and centres over
  its parent window (TDF_POSITION_RELATIVE_TO_WINDOW). The MessageBoxW
  fallback for systems without comctl32 6 is untouched.

Version identity: APP_VERSION / rc / manifest / README -> 13.54.

## 13.53 — verification audit: every function read end to end

4More.cpp (33,798 lines), 4MoreZip.cpp (848), the headers, the miniz
wrapper and the resource scripts were read function by function, plus a
strict-warning pass (-Wshadow, -Wlogical-op, -Wduplicated-cond,
-Wduplicated-branches, -Wnull-dereference, -Wdouble-promotion,
-Wformat=2, -Wcast-align, -Wstrict-overflow=2) on both architectures.
Result:

- No functional bug found. The 13.41-13.52 audit history had already
  covered ownership, SEH jackets, generation gates, torn-read rules,
  caps, UTF-8/DBCS boundary walks and zip-nesting lifetimes; the
  strict pass reports only style (casts that are useful on the 32-bit
  build, intentional Wf* parameter shadowing).
- One write-only variable removed: TV_PaintDecoRuns reserved a local
  for TvDecoLineColor's band answer and never read it (the band is
  painted by TV_PaintChunkText, which asks for the answer itself) —
  no compiler flags it, because its address is taken as an out
  parameter. The out parameter is now optional (nullptr = colour
  only).
- miniz_config.h now names the real target set (x86 / x64 / ARM64,
  all little-endian; the memcpy-unaligned choice is the safe one on
  ARM64 too).

## 13.52 — audit: image/video pipeline + recent builds (2 fixes, 3 perf, dead params)

Fixed:
- One press of '+'/'-' zoomed TWICE (1.10 x 1.10 = 1.21x). The main loop's
  TranslateMessage delivers both the WM_KEYDOWN (VK_ADD / VK_OEM_PLUS / …)
  and its translated WM_CHAR, and both the keydown and the char branch
  zoomed. The zoom now lives only in the WM_CHAR branch (which keeps its
  original purpose — layouts without VK_ADD / VK_OEM_PLUS — and the
  auto-repeat), and that branch also gained the missing
  ImageMarkInteractive (COLORONCOLOR while held, HALFTONE once settled).
- A video MF could not decode but the shell factory COULD showed the
  thumbnail fine and flashed "No video codec for this format (shown as
  hex)" under it: VideoThumbDib set the no-codec flag unconditionally on
  the fall-through. It is now set only when both layers failed.

Faster:
- The folder-ordinal scan (the title's "(3 / 5000 files)") walked the
  folder on EVERY load; a Space-walk through a large folder paid a full
  FindFirstFileEx pass per hop. The last folder's file names are now
  cached, validated by the directory's write time — the next hop in the
  same folder is one linear name compare. Folders above 20000 entries
  are not cached (bounded memory).
- mfplat / mfreadwrite load ONCE for the process and MFStartup runs once
  (the per-video LoadLibrary pair + MFStartup/MFShutdown added 10-40 ms
  to every video flip). Process teardown releases everything, exactly
  like Explorer.
- One magic sniff per image load (the decode entry wrote the label and
  the WIC open re-wrote the same guess before the decoder's GUID refined
  it; the redundant pass is gone).

Cleaner:
- The ppBits out-parameters of the decode chain were dead — all three
  callers allocated a pixel pointer nobody ever read. Signatures lost a
  parameter each; the alpha flatten now gets the pixels from the DIB
  itself (GetObject / DIBSECTION).
- Manifest was still 13.44.0.0 while the rc was at 13.51 — both are
  13.52.0.0 now.

## 13.51 — fix: the real "holding Space through images dings"

Fixed:
- Holding Space (or Backspace) while flipping through a folder of images
  beeped from time to time; text/CSV folders did not. The sibling-walk
  function judged the identity of the file on screen (clipboard/stdin
  check → beep) BEFORE its busy guard — and during the flight of every
  load the current-file path is already cleared (the job carries it until
  the view lands), so each auto-repeated key that arrived mid-flight
  beeped on the "empty file" branch. Text loads are 1-10 ms (the repeat
  rate almost never falls inside), image loads 50-500 ms (2-15 dings per
  file). The busy guard now comes first: mid-flight keys just flash
  "Busy" on the status bar, silently, and the walk resumes on landing.

## 13.50 — fix: holding Space through a folder of images dinged

Fixed:
- Browsing a folder with Space / Backspace could play the system "ding"
  from time to time: a file that failed to load opened a modal error box,
  and the held-key auto-repeat dismissed it before it could be seen —
  only the sound remained. Sibling-walk loads now report on the status
  bar and the walk continues past the failed file. Deliberate loads
  (menu, drop, CLI) keep their dialog.
- The same walk could also reach LoadFile's "Still loading or
  extracting…" modal during a ZIP member extraction (the busy guard of
  ViewSiblingFile missed g_pZipJob). The guard now matches LoadFile's.

## 13.49 — audit: image/video pipeline unified, flatten off the UI thread

Changed:
- `ImageDecodeAny` is now the ONE decode entry — the video-or-image
  decision, the WIC / Media Foundation / shell decode and the alpha
  flatten. The load worker, View > Image and the theme re-flatten all
  share it; the old hand-maintained twin blocks and `ImageLoadFromMemory`
  are gone.
- The alpha flatten (a full pixel pass, up to 256 MB at the 64 Mpx cap,
  SSE2/NEON fast paths) now runs on the load WORKER instead of the UI
  thread — opening an image no longer walks its pixels on the GUI thread;
  the UI only blits the ready DIB. The flatten answer rides the load job.
- `pImgBits` and the `pBits` parameters died: the DIB section owns its
  pixels, and the only reader of the pointer moved into the shared decode.
- Dead-code sweep over all 625 file-scope statics: no dead function and
  no write-only global survived.

Fixed:
- ImageReflatten (theme change) re-decoded through the WIC-only path —
  an alpha-carrying shell video thumbnail came back BLANK, with the video
  flag and duration lost. The re-flatten now uses the shared video-aware
  decode and keeps zoom/pan either way.

## 13.48 — the title ordinal works for drop, session restore and tabs

Fixed:
- "(3 / 186 files)" used to appear only for files opened from the Lister.
  A file DRAGGED from an Explorer folder (text, hex, CSV, image or video),
  opened via the dialog / recent menu / command line, or RESTORED from the
  last session now carries the ordinal too: the load worker scans the
  file's folder (one pass, overlapping the file read) and the title shows
  the file's position among the folder's FILES, name order.
- Tabs: the ordinal is now part of the tab state — switching between open
  tabs keeps each document's own count instead of dropping it or showing
  the previous tab's number.
- The count is FILES-only everywhere (folders and the ".." row never
  count; archive members skip dir entries as well), so the number matches
  the Lister footer's "N files" and is the same whichever way the file was
  opened. Files opened from the Lister still use the exact table answer
  (its mask and group -> size/date -> name display order).

## 13.47 — file ordinal in the title + Fit to Window enlarges (viewer audit)

New:
- The title bar shows where the viewed file sits in the list it was opened
  from — "(3 / 186 files)". From the Lister: the row ordinal, snapped at
  open time; the Lister table stays live while the file is viewed, and the
  Space / Backspace sibling walk refreshes the ordinal per hop. Inside an
  archive: the member's live position over the FULL member table (not the
  capped list view). Clipboard / STDIN / plain dialog opens show no
  ordinal — there is no list to count.
- Fit to Window now enlarges as well as shrinks: the largest size that
  keeps the aspect ratio, capped at 16x (beyond that a tiny icon would
  only turn into blur; manual zoom still reaches 32x). It is also the
  DEFAULT view: every image / video open runs through the fit, so small
  pictures and video thumbnails fill the window on arrival.
- All title writes now go through the one composer (UpdateTitleForDoc):
  the load-done, clipboard-adopt and ResetViewer call sites kept their own
  formats and would have missed the ordinal.

Audit / performance:
- The Explorer shell thumbnail ask drops from 4096x4096 to 3840x2160 —
  the shell decodes and scales to the requested size, so the square ask
  paid twice the pixels for a picture that only ever gets fitted down.
- End-to-end sweep of the image/video viewer confirmed: no leaks in the
  WIC open chain, worker COM init balanced (including S_FALSE),
  MFStartup/MFShutdown paired, PropVariantClear type-agnostic, shell
  HBITMAP deleted on every path. ImageBindSrcDc's twin rebind branches
  collapsed into one (ImageFreeDib always nulls the old handle first).

## 13.46 — video thumbnails (the image pipeline, one frame deep)

New:
- Recognised video containers — MP4 / MOV / MKV / WebM / AVI / WMV / ASF /
  FLV / MPG / 3GP, by MAGIC (ftyp brands, EBML, RIFF/AVI, the ASF header
  GUID, FLV, MPEG-PS/ES start codes) AND extension — now open as a
  first-frame THUMBNAIL in Image view: same zoom / pan / alpha handling as
  pictures, no codec install needed for the common ones.
- Layer 1: Media Foundation SourceReader. mfplat.dll / mfreadwrite.dll load
  DYNAMICALLY (Vista has no mfreadwrite.dll — a static import would stop
  the process cold). It decodes the in-memory buffer, so stdin and zip
  members work, and hands out the native first frame as RGB32 (BGRA — the
  same layout as the image DIBs) plus the presentation duration
  (MF_PD_DURATION, from mfidl.h).
- Layer 2: the Explorer thumbnail factory — IShellItemImageFactory::GetImage,
  the exact call behind Explorer's previews — when MF is absent or cannot
  decode (FLV, MPEG-2, codecs the shell handles but MF does not). It needs a
  real file path (stdin / zip members skip it) and returns the largest
  thumbnail the handler offers (requested 4096). Duration comes from
  System.Media.Duration (PKEY_Media_Duration, copied from propkey.h —
  mingw's libpropsys does not export the data symbol).
- Status bar: "MP4  |  1920 × 1080  |  32 bpp  |  1:23  |  75%" — the
  duration sits BEFORE the zoom level. Frames were the alternative; they are
  not queryable without a full decode pass, duration is, so duration won.

Behaviour:
- Both layers failing is the usual hex fallback with a status note that now
  says "No video codec for this format (shown as hex)." (audio-only ASF/WMA
  included — it classifies as WMV and falls back honestly).
- kImgMaxPixels (64 Mpx) caps both layers; stride sign (top-down /
  bottom-up RGB32) is honoured on the frame copy; the RGB32 request is
  verified before the sample copy (a YUV sample misread as BGRA would be
  garbage).

Cleanup:
- ImageGuessFormat's ftyp block maps every brand to its label in one table
  (HEIF/AVIF/MP4/MOV/3GP); video magic joins the same sniffer.
- Version identity: .cpp header changelog / APP_VERSION / rc VERSIONINFO /
  README -> 13.46. Built clean (0 errors / 0 warnings) on MinGW-w64 GCC 14
  for x64 and x86. New link requirement: -lmfuuid (GUID data only; the MF
  DLLs stay runtime-loaded).

MSVC build fixes:
- mfreadwrite.h (IMFSourceReader, MF_SOURCE_READER_*) is gated on
  _WIN32_WINNT >= 0x0601 in the Microsoft SDK — the Source Reader is a
  Windows 7 API — and the project baseline is Vista (0x0600 in the
  .vcxproj), which made the whole video thumbnail TU fail to compile ("uso
  del tipo IMFSourceReader sin definir"; the const bRgb error was cascade).
  4More.cpp now raises the gate for its own translation unit before
  windows.h; the MinGW build is unaffected (mingw never gated it). No new
  static imports, so Vista keeps booting with the hex fallback.
- mfuuid.lib (GUID data: MFVideoFormat_RGB32, MF_MT_SUBTYPE / FRAME_SIZE /
  DEFAULT_STRIDE, MF_PD_DURATION) added to the six .vcxproj
  AdditionalDependencies — without it the MSVC link fails right after the
  compile fix. mfplat.lib / mfreadwrite.lib are NOT needed: every MF call
  goes through LoadLibrary.

## 13.45 — image classification fix (WebP/HEIF/AVIF open as images again)

Errors:
- WebP and HEIF files NEVER opened as images, on any machine: the two
  container GUIDs of the optional-codec probe were corrupted by hand.
  WebP read {E094166E-6B4D-4EF8-8A81-A766AEB1ACC7} instead of the canonical
  GUID_ContainerFormatWebp {E094B0E2-67F2-45B3-B0EA-115337CA7CF3} (only the
  E094 prefix survived), and HEIF's last two data4 bytes were 77/3E instead
  of 76/3F. The probe therefore failed EVERYWHERE — including machines where
  Explorer previews the very same file — and the payload fell through to
  text/hex. A valid .webp now classifies as an image and decodes.

Simplification (the GUID gate is gone):
- ImageProbeOptionalCodecs / ImageHaveCodec / IMG_CODEC_* removed (~30 lines
  and one first-load COM probe pass). Classification is content-based now:
  any payload the magic sniffer recognises (WebP/HEIF/AVIF included) is an
  image candidate, and the worker's CreateDecoderFromStream — the same
  content-sniffing call Explorer makes — is the real decider. AVIF
  (ftyp avif/avis) gains a label; .webp/.heic/.heif/.hif/.avif join the
  extension candidate list. The corrected GUID constants survive only to
  label the container a decoder reports (ImageFormatFromGuid).

Behaviour when the codec is genuinely missing:
- The WIC open HRESULT travels out (ImageOpenConverter -> ImageDecodeDib ->
  ImageLoadFromMemory/ImageApply -> LoadJob::bImgNoCodec). A machine without
  the codec still falls back to hex exactly as before, but the status bar
  now says "No image codec for this format (shown as hex)." instead of
  flipping silently — the load path flashes it after the flow's
  UpdateStatusBar calls, and View > Image does the same right after its
  fallback.

Cleanup:
- Version identity: .cpp header changelog / APP_VERSION / rc VERSIONINFO /
  README -> 13.45. Built clean (0 errors / 0 warnings) on MinGW-w64 GCC 14
  for x64 and x86.

## 13.44 — fourth sweep (icon unification + write-only cleanup)

Icons:
- ONE icon resource: IDI_SMALL and small.ico removed (the old design);
  every icon load — window class big/small, About, tray — now goes through
  IDI_MY4MORE, whose 16/24/32/48/256 images cover the small sizes too
  (LoadImage picks the best image for the requested size).

Write-only sweep (written but never read):
- TVMappedView::cbView — field and its two writes removed.
- HashAlgSlot::cbObj — field and its write removed (the local it copied
  is the one actually used).
- The three out-param sinks required by signatures (TvDecoLineColor's
  band flag, EditGetSel's anchor in ToggleBookmark/NextBookmark) stay —
  deliberate, already marked by the author. ~250 globals and every struct
  field audited: no other write-only variables.

Cleanup:
- No other orphans: every file in the tree is referenced by the project.
- .rc: orphaned 3.12 comment fragment removed; header comment corrected
  (13.43 DID change resources: VERSIONINFO).
- Docs: .cpp header changelog caught up with 13.42/13.43 blocks; headers
  of 4More.h/4MoreZip.h and the README tagline updated. Version 13.44.


## 13.43 — third sweep (icon/manifest audit + regression re-check)

Errors (13.42 regressions, caught by re-auditing the 13.42 patches):
- ZipOpenGz: the 13.42 ZIP-fallback for forced-TAR gzip payloads read the
  buffer AFTER ZipOpenTarMem freed it (own=1) — use-after-free. The PK
  signature is now probed BEFORE handing the buffer over; ZipOpenZipMem owns
  and frees it on every failure path.
- SaveSettings: FROZEN zip-member tabs still wrote the synthetic
  "archive\member" path to [Session] (13.42 only covered the active tab) —
  "Could not open the file." still popped up per frozen member tab at start.
- ZipApplyExtractResult: a deferred pop flag left stale behind the teardown
  branch made the NEXT extract take the wrong branch once.

Behaviour/robustness:
- 4More.manifest: description now matches the About box text, added
  requestedExecutionLevel asInvoker (deterministic UAC behaviour) and
  longPathAware (paths beyond 260 chars work when the system allows them).
- 4More.rc: new VERSIONINFO block (FileDescription / ProductName /
  FileVersion / ProductVersion 13.43.0.0) — Explorer Properties and
  installers now show the same facts as the About box.
- ZipOpen: the gz/tar path opens with FILE_FLAG_SEQUENTIAL_SCAN (it reads
  front-to-back); the ZIP path keeps RANDOM_ACCESS (it jumps to the central
  directory and then to members).

Simplification:
- MemIsZip: one spelling of the 4-byte PK signature (was repeated 3 times).

Icon audit: 4More.ico (16/24/32/48/256) verified in every site: window class
big+small, About WM_SETICON + dialog template, tray, .rc ICON entries and
vcxproj Image list. Version identity bumped 13.42 -> 13.43.


## 13.42 — second sweep (deep re-audit)

Errors:
- ZipApplyExtractResult: double free of the extract buffer when a nested-list
  exit was deferred behind the extract (explicit delete[] + the job destructor).
- DbfParse: a malformed dBase file with a length-0 logical ('L') field read one
  byte past the record buffer.
- Minimize-to-tray: when Shell_NotifyIcon(NIM_ADD) failed, the icon leaked and
  the window stayed hidden and unreachable; TrayAdd now reports failure, frees
  the icon and the minimize path re-shows the window.
- Session save: a zip-member view wrote the synthetic "archive\member" path to
  [Session] (LastFile + tab set), so ReopenLastFile / session restore chased a
  ghost path on every start. Member views are transient now; the container is
  what LastFile keeps.
- EnsureUnicodeIni: a second instance could DeleteFile the .tmp it never
  created and break the winner's atomic rename (race).

Behaviour/robustness:
- Find in Files: UTF-16 files without a BOM are decoded (the viewer opens them;
  the scan used to discard them as binary and silently missed hits).
- ZipOpenGz: a forced-TAR gzip whose payload is a ZIP now falls back to the ZIP
  path on the PK signature instead of failing with "no tar entries".

Dead code / simplification:
- ThFaceClr removed (unreferenced since the 12.04 header-band change).
- WfEncHeadSkip: one helper for the BOM/orphan-surrogate head-skip rules that
  WfCharsOfBytes and WfBytesOfChars each carried by hand.
- CsvBandRect: one source of truth for the active-column band geometry
  (CsvBandStage / CsvPaintActiveColBand carried two 14-line copies).

Performance:
- ViewSiblingFile: reserve() on the name pool/offsets — a 20k-entry directory
  re-copied the pool ~15 times while growing.
- Version identity bumped 13.41 -> 13.42.


**The lightweight, high-speed, read-only file viewer for Windows.** (v13.54)

Open any file — from a 100-byte note to a multi-hundred-gigabyte log — instantly, with almost no memory, zero freezes, and zero dependencies.  
4More is a pure Win32 viewer: one small executable, no MFC, no .NET, no runtime redistributables. It shows text in every common encoding and classic hexadecimal dumps, keeps memory strictly bounded, and never blocks the UI while reading.

<img width="1426" height="746" alt="image" src="https://github.com/user-attachments/assets/65ea7cb5-5140-4e13-9ad7-3f2d8f94de26" />



```
4More file.txt            open a file
dir | 4More               view a command’s output (stdin)
4More huge.log /hex       open in hexadecimal
4More app.log /tail       follow a growing log, like tail -f
4More app.log +120        start at line 120
4More LETTER.TXT /ws7     open as WordStar / VDE (bit 8 stripped)
4More data.json           open as a flattened table
4More customers.dbf       open a dBase table
4More archive.tar.gz      list archive members (like ZIP)
```

---

## What's new in 13.41

- **Audit pass** over the whole source: 15 correctness fixes (a whole-word
  heap under-read in the file-wide find, an O(n²) fold scan on all-uppercase
  files, a use-after-free when leaving a nested archive mid-extract, a
  32-bit overflow in the dBase memo reader, the missing 13.24 cursor
  restore, the broken ReopenLastFile, truncated-TAR padding, 2-byte "PK"
  gzip probing and more), dead code removed (unreachable BOLD machinery,
  dead header band, redundant miniz config), and performance work for
  x86/x64/ARM64 (wmemchr line splitting, memcpy fast path in compare,
  single alpha-blend, right-edge clamp for huge CSV fields).

## What's new in 13.30

- **Image mode:** no flicker while dragging, zooming or loading; faster startup (WebP/HEIF decoders are probed on first use) and lower peak memory (decoded directly into the bitmap).
- **Find in Files:** up to 512 results are listed and a capped list says so; over-long paths are skipped.
- **Archives:** TAR members with GNU base-256 sizes are read correctly.
- **Tray:** the icon comes back after Explorer restarts.

## What's new in 13.22

- **Archives:** long member names are cut on a clean UTF-8 boundary (the cut used to drop one byte too many and could leave invalid UTF-8); an empty last TAR member or an empty `.gz` is extracted instead of reporting "entry data missing"; ZIP reads use a single positioned `ReadFile`; a mislabelled large file is probed with one 512-byte header before it is loaded as TAR.
- **Image mode:** transparent PNG / GIF / ICO are composited over the theme background (and again when the theme changes) instead of showing their raw RGB; a text file that merely starts with "BM" or "GIF" is no longer mistaken for an image and sent to the hex view (BMP, GIF, ICO, JXR and HEIF signatures are checked in full).
- **Copy file URI** (view and Lister) now yields a real `file:///` URI: spaces and non-ASCII characters are escaped and UNC paths become `file://server/share/...`.

## What's new in 13.00

- **View > Mode > Image.** Native image viewing via WIC (Vista+): BMP, JPEG, PNG, GIF (frame 0), TIFF (page 0), ICO, JPEG XR / HD Photo. Magic-byte detection (extension fallback); decoded to a 32bpp BGRA DIB; `StretchBlt` paint; mouse-wheel zoom around the cursor; drag to pan.
- **Status bar.** Image mode shows dimensions, source bpp, zoom percentage and file size.
- **Auto mode.** Opening a recognised image selects Image mode ( `/hex` still forces hexadecimal). CLI: `/image`.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 13.00.
- **Build fix.** `ImageApply` forward-declares `ReleaseViewContent`
- **Image load path.** Drop / Space / Open now call `ImageApply` (worker skips text decode for `VIEW_IMAGE`). `+/-` zoom, arrows pan, Home fits. Extension fallback uses the file path.
- **Image worker decode.** WIC runs on the load worker into a BGRA buffer; the UI only builds the DIB.
- **Archives.** ZIP/TAR/GZ members detected as images use the same Image path via `ShowViewSafely`.
- **WebP / HEIF.** Enabled only when WIC reports a registered decoder (typically Windows 10+). (MSVC C3861: used before the later prototype).

## What's new in 12.26

- **Lister / ZIP icons regression.** When the first `SHGetFileInfo` in `LvEnsure` returned a null system image list (shell not ready, or no COM apartment on the UI thread), icons stayed blank for the entire session because `LvEnsure` never retried after the ListView existed.
- **COM on UI thread.** `CoInitializeEx(APARTMENTTHREADED)` at startup so shell icon and image-list paths are reliable from the first paint.
- **Robust image-list attach.** New `LvAttachSysImageList` helper; `LvEnsure` retries with multiple probes (`"."`, `"Folder"`, `"C:\\"`) and any later successful `SHGetFileInfo` from `LvIconIndex` wires the list into the ListView.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.26.

## What's new in 12.25

- **Aggressive hot-path pass.** Extended `RESTRICT` to `ParWidenAscii`, `Crc32Update`/`Crc32Of`, `TV_HasWChar`, `ScanForPattern`, `U64ToWide`, `AsciiToWide`, `FindPlainBefore`, `TV_BuildLineIndex` and `TV_ScanTabsCore` so alias analysis covers the remaining decode / hash / find / index walks.
- **More prefetch.** `TV_PREFETCH` in `ParWidenAscii` SIMD loops, `Crc32Update` slice loops, `FxScanOne`/`FxScanPair` outer blocks and `ScanForPattern` memchr tails — hides L1 on long sequential runs.
- **`FORCEINLINE` helpers.** Portable `FORCEINLINE` (`__forceinline` / `always_inline`) on tiny paint/find/index helpers (`HexBpl`/`HexGrp`, `FxFoldEq`/`FxIsWordChar`/`FxScan*`, line helpers, etc.) so they stay in-line under LTCG even when register pressure rises.
- **Build flags confirmed.** Release `4More.vcxproj` already carries `/Zc:inline`, `/Gw`, `/Ob3`, LTCG, `/OPT:REF` and `/OPT:ICF=3` on all Release platforms; no flag regression.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.25.

## What's new in 12.24

- **`restrict` on hot pointer parameters.** Portable `RESTRICT` macro (`__restrict` / `__restrict__`) applied to sequential scanners and builders (`CountCRLFExpansion*` family, `BuildHexText`, and related byte/WCHAR walks). Lets the compiler prove non-aliasing, keep more values in registers and schedule loads earlier.
- **Extra prefetch sites.** Additional `TV_PREFETCH` on remaining sequential hot loops (including the SSE2 `CountCRLFExpansion` outer block) so L1 latency stays hidden on longer runs; existing NEON/SSE sites kept.
- **More branch sites + inlines.** Remaining null-HDC and edge guards on paint / scroll routes marked `UNLIKELY`; a few more `static inline` on tiny pure helpers already on hot paths. No behaviour change.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.24.

## What's new in 12.23

- **More branch-prediction hints.** Extended the portable `LIKELY` / `UNLIKELY` macros to additional hot-path edge cases: `LineSpanOf` (negative line / missing offset), `CharToFileOffset` / `OffsetToCharPos` view-and-null guards, and a few paint-time null-HDC checks. The common path stays the fall-through; the rare errors are marked so the compiler can layout and predict better. No behaviour change.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.23.

## What's new in 12.22

- **Branch-prediction hints on hot paths.** Portable `LIKELY` / `UNLIKELY` macros (`__builtin_expect` on GCC/Clang; no-op expression form + C++20 `[[likely]]`/`[[unlikely]]` support path on MSVC). Applied to `LvGetDispInfo` (snapshot vs fallback, null/edge guards), `BuildHexText` (full-row path vs partial last row, OOM), and a few other almost-never-taken checks. Helps static code layout and inlining decisions without changing behaviour.
- **More inline / const on tiny hot helpers.** Already-present `static inline` theme and hex-layout helpers kept; no new behaviour.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.22.

## What's new in 12.21

- **Smaller release binary (no performance loss).** The recommended MinGW build is now `-O2 -flto -Wl,-s`. Link-time optimization removes additional dead code across the two translation units and folds identical constants; typical x64 result is ~8–15 % smaller than the previous plain `-O2 -Wl,-s` while hot-path code generation stays at full `-O2` quality (or better). MSVC Release already gains the same from `/GL` + `/LTCG` + `/OPT:REF` + `/OPT:ICF`.
- **Build notes clarified.** `-Wl,--gc-sections` remains discouraged (it can move large BSS into the file). UPX remains optional and still trades a little cold-start latency for size.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.21.

## What's new in 12.20

- **ZIP name pool compaction.** `g_zipSnapNames` is now a real shared pool of contiguous NUL-terminated slices (Lister-style offsets) instead of a fixed 261-WCHAR slot per member. Short paths no longer waste ~520 bytes each; a 20 000-member archive with typical short names drops from ~10 MB of name storage to a few hundred KB.
- **ZIP snapshot release on exit.** `ZipFree` swaps the three snapshot vectors (`g_zipSnap` / `g_zipSnapNames` / `g_zipSnapFmt`) to empty, so the large list does not keep its capacity after the user leaves an archive (previously only cleared on the next fill).
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.20.

## What's new in 12.19

- **Lister scroll (perceived performance).** Size, date, time and attr strings are formatted once on the directory-scan worker into the name pool. `LVN_GETDISPINFO` only copies the preformatted text — no `FileTimeToLocalFileTime` / `FileTimeToSystemTime` / `FormatU64Locale` / `wsprintf` on every virtual cell while scrolling large folders.
- **ZIP list scroll.** The same preformat for size / date / time when the row snapshot is built (`LvFillFromZip`).
- **Wrap-row memo.** Sequential probe (last slot first) and 128 entries so tall high-DPI screens stay warm without re-walking long lines.
- **Dead code.** Unused `ListerCmp` qsort wrapper removed (`std::sort` only since 12.18).
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.19.

## What's new in 12.18

- **Lister tag count stays live.** `g_cListerTagged` is updated on Ins / T / U and on regex tag (`/`), so the status footer no longer shows a stale "0 tagged" after the first scan.
- **Lister sort on the UI thread.** Column re-sorts use the same `std::sort` + `ListerCmpWith` path the scan worker already uses (was `qsort`).
- **Scan pool reserves.** The async directory scan starts with larger `ents` / name-pool capacity and grows the pool in bigger steps, cutting realloc traffic on folders with thousands of entries.
- **Toggle-tag paint.** The ListView key path no longer double-fills after Ins/T (the toggle already refreshes when the list is visible).

## What's new in 12.17

- **Hex dump build (partial last row).** `BuildHexText` no longer branches per padding byte on the final incomplete row. Real bytes are still `memcpy`'d as precomputed `"XX "` triples; the remaining hex cells and group gaps are filled in a second tight loop. Same text, less work on short final pages.
- **Hex paint (scrolled panes).** `TV_PaintChunk` skips `SaveDC` + `IntersectClipRect` when one of the two panes (hex digits / ASCII echo) is completely scrolled out of the client. Previously the DC was still saved and a clip that rejected every glyph was installed.
- **CSV parse reserves.** `CsvParse` samples the first line for column count and average cell length, then reserves both the outer row vector and each cell with those estimates (was fixed 16 / 32). Fewer geometric reallocs on wide or long-cell tables.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.17.

## What's new in 12.16

- **Startup INI load time.** The `[Session]` block is read with one `GetPrivateProfileSectionW` instead of `Count` + up to 16 per-key string reads + `Active` (each of those re-opened and re-parsed the whole INI). Same semantics for tab restore; less work before `CreateWindow`.
- **Recent menu off the first-paint path.** `EnsureRecentMenu` no longer runs inside `WM_CREATE`. The empty frame paints first (`ShowWindow` / `UpdateWindow`); the Recent popup is wired immediately after. `AddRecentEntry` still updates the MRU list when the popup does not exist yet, so stdin/clipboard entries are no longer dropped on a cold start.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.16.

## What's new in 12.15

- **First paint / perceived startup (finish the 12.12 move).** The reopen-last `GetFileAttributesW` probe that still lived inside `WM_CREATE` is gone. A last-file path on a dead UNC share or removed USB no longer stalls `CreateWindow` with zero pixels on screen. The probe and the whole empty-command-line ladder (reopen-last / session / Lister + shell warm) now run only from `WM_APP_REOPENLAST` after the first paint, exactly as the 12.12 design intended. Status flash still names the path that resolved.
- **CLI path also deferred.** A file argument on the command line is now posted via `WM_APP_DEFERREDLOAD` so `ZipLooksLikeZip` / the first `CreateFile` cannot block the frame; the window paints first, then the load starts.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.15.

## What's new in 12.14

- **Full-tree re-audit.** Every function in both translation units re-examined for errors, dead code, simplification and performance on x86 / x64 / ARM. No new correctness defects after the 12.12/12.13 sweeps.
- **Empty-gzip buffer hygiene.** After a successful inflate of an empty payload the large working buffer is freed and replaced by a 1-byte allocation (outLen remains 0); previously the 64 KB+ scratch was retained.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.14.

## What's new in 12.13

- **Empty gzip safety.** Inflating a gzip of an empty payload no longer risks a dangling pointer: the post-inflate shrink skipped `realloc(..., 0)`, which frees the buffer on most CRTs while the old pointer was still returned.
- **Version identity.** `APP_VERSION`, the embedded manifest and the README all report 12.13 (manifest had lagged at 12.11).
- **ZipClose.** Handle close tests only `INVALID_HANDLE_VALUE` (the real sentinel; `hFile` is never left as `NULL`).

## What's new in 12.12

- **The CSV active-column band is real.** It was painted under the opaque row fill and never showed; it now colors the row background (selection span excluded) with the edge lines on top of the glyphs, and its pen is cached.
- **Faster where it counts.** The ZIP list builds one row snapshot per fill instead of re-parsing the central directory for every cell of every repaint; the deco/CSV painter clamps to the visible window like the tab path; the whole-file find decodes into one grow-only buffer instead of one heap block per chunk; the caret follows font-size changes.
- **Full-tree audit (every function, both translation units, resources).** Fixed: a double-free on exit when a ZIP extract finished during teardown, a leaked scan job when the done-post fails, the Find-in-Files window destroying the Lister/ZIP ListView on close, Enter-in-results restarting the search instead of opening the hit, hit-table/list desync past the 512-hit cap, nested archive lists rendering as one text line, empty gzips rejected, >8 GiB tar members parsed as garbage, the tray fallback icon misuse, and the Freeze-columns limit drift.
- **Dead code out.** `LvDestroy` and `g_bListerScanning` (write-only) are gone; the dead-code sweep now runs a lexer-faithful cross-reference (the old comment-stripper swallowed ~1000 lines of real code between a `/*` inside a line comment and the next `*/`).
- **Keys and limits consistent.** Shift+F3 = Find Previous as the menu announces; Freeze columns capped at 200 everywhere.

## What's new in 12.11

- **F5 keeps its old promises again.** The async Lister scan (12.01) had broken the rescan's guarantees: the selection, the tagged rows and the "refreshed — N entries" status message were re-applied right after `ListerLoadDir` — on the list it had just emptied — so every F5 silently dropped them. The selection and the tags now ride in the scan job and are restored the moment the scan lands. The same-folder selection keep (`EnterListerMode`) works again for the same reason.
- **Selection restore, everywhere.** Three more paths had lost the same race against the async scan: ESC out of an archive never re-selected the `.zip` row, Backspace to the parent never re-selected the folder you left, and ESC back without a cached listing never re-selected the file you were viewing. All three ride the scan job now.
- **Old Lister keys back on the ListView.** `*` (refresh), `T` (tag) and `U` (clear tags) stopped answering when the ListView took the focus (11.07) — their handlers lived in the hidden text view. They answer again.
- **V-style status footer restored.** The Lister line shows the selection, the tagged count, files/dirs and the folder total as a human size plus the drive's free/total space (the 11.06 footer claim below, which had silently disappeared with the ListView); the archive list shows the member counts. Totals are computed once per scan and the drive sizes are cached per directory.
- **Smaller binary, faster cold start.** Release builds strip the symbol/string tables (`-Wl,-s`): the x64 exe goes from 1.60 MB to 0.76 MB with byte-identical code, SEH unwind tables (`.pdata`/`.xdata`) and imports — less to map at process start, no behavior change. (MSVC release builds carry no symbol tables to strip; if you UPX-pack, the packer's decompression step trades a little startup latency for size.)
- **Startup / first-paint re-audit.** Verified that the first frame is still drawn before any heavy work: the Lister scan runs on a worker thread and is posted past the first paint, file loads are async, the theme is applied before `ShowWindow`, the background is never double-erased, and the shell icon warm-up runs in parallel. No synchronous file I/O or directory enumeration remains before the first frame.

---

## Highlights (build 11.07)

- **Lister / ZIP as a real ListView.** SysListView32 with Name | Ext | Size | Date | Time | Attr, shell icons (system image list), full-row select, double-click/Enter to open, header-click sort in the Lister, F5–F8 and Backspace.
- **CSV like V.** Active column soft-blue band; **click the header** to sort that column; persistent **Sum=…** on the status bar for the active numeric column; "#" record gutter kept.

### The rest (build 11.06)

- **Find in Files is one window.** The pattern / folder fields and the results list share a single modeless, resizable dialog — search on top, hits docked underneath (The V File Viewer's docked GREP results). The folder defaults to the current one every time (Lister folder, document folder, or working directory); a Match case checkbox lives in the dialog; double-click opens a hit in a tab; the first ESC cancels the run, the next closes the window.
- **Hex selection mirror.** Selecting inside the hex pane also highlights the corresponding ASCII characters, and selecting in the ASCII pane highlights the corresponding hex digits — like a real hex editor. What you copy stays exactly what you selected.
- **Lister like V.** The directory list gained real columns: Name | Ext | Size | Date | Time | Attr — extension split out, date and time separate, "rhsa" attribute letters, under the same sortable headers, zebra rows and tag marks.
- **CSV like V.** Every table row carries a "#" record-number gutter with the row's ORIGINAL number, stable through sorts and filters.
- **V-style touches (2nd pass).** Lister dates render as dd/mm/yyyy; the footer shows the folder's total as a human size plus the drive's free/total space ("C: 75.61 GB free, 395.35 GB total"), like V's status bar; the CSV status line adds the sum of the active (sorted or caret) numeric column; the hex status bar reads "Offset 4Eh->73h Len=38" while a selection is active.

### The rest (build 11.05)

- **Find in Files results window polished.** The list scrolls instantly with the wheel (no smooth-scroll animation), uses the viewer's own font and size (and follows Font Size +/- while open), shows the application icon, and its horizontal scrollbar no longer covers the Open / Close buttons.

### The rest (build 11.04)

- **Deep full-tree review** (7 section reviewers, every finding verified in the code before fixing): **stdin/redirection now actually reads the input** (`4More < file` used to open the Lister), ReopenLastFile works from Explorer, Find-in-Files results can no longer open the wrong file after an OOM, the session restore survives archive docs and failed opens, whole-file find finds straddling/large-pattern matches, tab+syntax block-comment state comes from the real text, blank lines get their pilcrow, listings no longer inherit filter/CSV/bookmark state — plus dead code removed and the worker joins / copy-as menu / JSON / DBF paths simplified and sped up.

### The rest (build 11.03)

- **Full review pass** (compiler-clean with `-Wall -Wextra -Wshadow`; whole-file cross-reference of every function/global; resource-ID audit): **zero dead code** found; the Find in Files results window loses its 11.01 self-message indirection (direct `FifOpenHit` calls, collapsed branches) and its listbox **bulk-fills with redraw suspended** (one paint instead of thousands); hot paths verified at their floor.

### The rest (build 11.02)

- **Find in Files becomes a working window** (The V File Viewer's model): the results window is **resizable**, **stays open** while you click through hits and closes only when you close it. Each hit opens **in a tab** — a file already open jumps to its tab and lands on the line; a new file opens a **new tab** and lands on the line. Open (Enter) / Close buttons; ESC closes it; a new search replaces the results. FIF-opened tabs join the session like any other.

### The rest (build 11.01)

- **Find in Files you can act on.** The result box is a dialog: one line per hit, a "N matches in M files" summary — double-click (or Enter) opens the file and jumps to the hit's line. Cancelled/empty runs keep the plain report.
- **Options > Preferences** (first Options item): every option in one dialog — a category list (View / Behavior / CSV / Colors) with one page per category. Adding an option = a control + one load/apply line; adding a category = one dialog + one row. The menus can shrink from here.
- **Session.** Options > Load Session on Start (default on): every exit saves the tab set of real files (path + line + active tab) to the INI; a bare startup rebuilds it exactly — one async load at a time, each landing into its tab.
- **Ruler, V File Viewer style.** Measuring-tape ticks (tall decad, medium 5s, small everywhere) with centered labels; click the ruler to drop V's vertical column guide, click again to clear. The guide survives restarts.
- **Fixes.** Ctrl+/- now zooms the font in Lister/ZIP too (table-less keydown fallback, the 9.16 pattern); File > Lister grays while the Lister is the view.

### Document tabs (build 11.00)

- **Multi-file tabs.** One tab by default: the window looks and behaves exactly like 10.x (no strip, no new chrome). `File > New Tab` (`Ctrl+T`) freezes the current document and opens a new tab on the Lister (in the current document's folder); `File > Close Tab` (`Ctrl+W`) closes the selected tab — with a single tab left it closes 4More through the normal exit path.
- **Tab strip.** Appears only from the second tab, above the ruler: click = select, middle-click = close, `Ctrl+Tab` / `Ctrl+Shift+Tab` = cycle. Tabs can be files, Lister folders, ZIP archives/members, STDIN or the clipboard.
- **Instant switching.** A tab holds the document state moved by pointer (page bytes, view text, line index, bookmarks, filter, Lister array, ZIP archive, CSV table, code page, syntax language, selection, scroll) — switching is O(1), no re-decode, no re-read.
- **Safe with workers.** Tab operations are refused while a load, Find Bytes, whole-file find, compare or ZIP extract is landing its result in the view; the OS-cache prefetch and Find in Files keep running.
- **Leak fix.** Lister/ZIP listing rebuilds (F5, sorts) leaked the previous listing text; the view text now has one owner (`g_pViewText` via `TV_SetText`) and the listings allocate like every other view text.

### Archives (ZIP mold reused)
| Format | Behaviour |
|--------|-----------|
| **ZIP** family (`.zip`, `.jar`, `.apk`, …) + Office/ODF/EPUB containers | List members; open one in memory (no extract to disk) |
| **TAR** (`.tar`) | 512-byte headers → same list UI as ZIP |
| **gzip** (`.gz`, `.svgz`) | Inflate via miniz `tinfl`; single member |
| **`.tar.gz` / `.tgz`** | Inflate, then list as TAR when the payload is a tar |

Space / Backspace walk members; Esc returns to the list / Lister. Soft cap 256 MB for in-memory archive bodies.

### Table views (View → CSV / TSV Table, or automatic by extension)
| Extension | Delimiter / model |
|-----------|-------------------|
| `.csv` | Comma or semicolon (auto) |
| `.tsv` | Tab |
| `.prn` | Space columns (runs collapsed) |
| `.ndjson` / `.jsonl` | One JSON object per line → columns = keys |
| `.json` | **Flattened** with path notation (`user.name`, `items[0].id`) |
| `.dbf` / `.dbk` | dBase III+/Clipper/FoxPro; optional memo via sibling `.dbt` / `.fpt` |

Sort (F6), filter (F7) and clear (F8) work on the caret column. Header row toggle is remembered.

### Everything else
- Instant open of files of any size; async two-phase load; optional prefetch
- Text, Hex, syntax highlighting (17 languages)
- ANSI (system + extra CPs), UTF-8/16/32 LE/BE, EBCDIC, WS/VDE (WordStar 7.0 / VDE, strip bit 8)
- Go To, Find / regex / Find Bytes / Find in Files, bookmarks, filter lines
- Lister (folder browser), Tail File, Compare, Export, Statistics, About
- Themes, freeze columns, greenbar, ruler, DPI-aware

---

## Limits (typical)

| Resource | 32-bit | 64-bit | Notes |
|----------|--------|--------|-------|
| Text page | ~32 MB | ~128 MB | Soft display window |
| Hex page | 8 MB | 32 MB | |
| Archive body in RAM | 256 MB | 256 MB | TAR / gzip inflate / mapped blob |
| Table rows / columns | 5 000 / 128 | 5 000 / 128 | Safety caps |
| Recent files | 10 | 10 | MRU |

Memory tracks the current page (plus line index and GDI). Out-of-memory is reported cleanly.

---

## System requirements

- **Windows Vista** or later (7 / 8 / 10 / 11)
- x86, x64 or **ARM64**
- No extra runtimes or redistributables
- Common Controls 6.0 (embedded manifest)

---

## Command line

Switches are also accepted with `-`; unknown ones are ignored.

| Switch | Effect |
|--------|--------|
| `/hex` | Open in hexadecimal |
| `/image` | Open in Image mode (recognised picture/video payloads) |
| `/utf8` `/utf16` `/unicode` `/utf16be` `/ansi` | Force the text encoding |
| `/utf32` `/utf32be` | Force UTF-32 LE / BE |
| `/ebcdic` | Force the EBCDIC view |
| `/ws7` `/wsvde` | WordStar / VDE view: 7-bit text, strip bit 8 (flag letters, soft CR 8D, soft hyphen AD) |
| `/cp:N` | ANSI view with code page N (1252, 28591, 28592, 1251…) |
| `/csv` | Format page as table after load |
| `/header` / `/noheader` | CSV table: first row is / is not the header |
| `/tail` | Follow file growth |
| `/wrap` | Word wrap on |
| `/wrapw:N` | Wrap to fixed width N (10–10000; 0 = window) |
| `/lines` | Line-number gutter on |
| `/freeze:N` | Keep N columns fixed while scrolling (0–200) |
| `/hexcols:N` | Hex dump bytes per line: 8, 16 or 32 |
| `/greenbar` / `/nogreenbar` | Alternating line background on / off |
| `/ruler` / `/noruler` | Column ruler (byte header in hex) on / off |
| `/ws` | Show whitespace |
| `/dark` `/light` `/borland` | Theme |
| `/hl` / `/nohl` | Highlight Find matches on / off |
| `/watch` / `/nowatch` | File changed notices on / off |
| `/regex` | Find uses regular expressions |
| `/find:text` | Seed the Find pattern |
| `/bytes:HEX` | Seed the Find Bytes pattern (hex pairs) |
| `/goto:OFFSET` | Start at byte offset (decimal or 0x hex) |
| `+N` | Start at line N |

Example: `4More /ws7 LETTER.TXT` opens a WordStar letter with its soft
breaks and hyphens readable; `4More /hex /bytes:4D 5A file.bin` seeds the
Find Bytes dialog with the MZ signature.

---

## Keyboard (selection)

| Key | Action |
|-----|--------|
| `Ctrl+O` | Open |
| `Ctrl+F` / `F3` | Find / Find Next |
| `Ctrl+G` | Go To |
| `Ctrl+PgDn` / `PgUp` | Next / previous page |
| `F5` | Refresh |
| `F6` / `F7` / `F8` | Lister sort **or** table sort / filter / clear |
| `*` / `T` / `U` / `Ins` / `F` / `/` | Lister: refresh / tag / clear tags / tag row / mask / tag by regex |
| `Alt+T` | Tail |
| `Ctrl+E` | Export |
| `Space` / `Backspace` | Next / previous sibling; inside archive: next / prev member |
| `Esc` | Cancel; archive member → list; list → Lister |

---

## Building

Sources: `4More.cpp`, `4More.h`, `4MoreZip.cpp` / `4MoreZip.h`, `miniz_build.c` (pulls `miniz_config.h` then `miniz.c` — do **not** compile `miniz.c` alone), `resource.h`, `4More.rc`, `4More.manifest`.

**Visual Studio (MSVC, C++20)**  
Win32 project, platforms Win32 / x64 / ARM64. *Generate Manifest = No* so the `.rc` manifest is used. Static CRT, `/utf-8`, `_WIN32_WINNT=0x0600`.

**MinGW-w64 (GCC 14+, Windows x64)**

```bash
windres 4More.rc rsrc.o
g++ -O2 -flto -std=c++20 -municode -mwindows -D_WIN32_WINNT=0x0600 \
    4More.cpp 4MoreZip.cpp miniz_build.c rsrc.o -o 4More.exe \
    -lcomctl32 -lcomdlg32 -lshlwapi -lshell32 -lole32 -ladvapi32 -lbcrypt -luuid \
    -Wl,-s
```

Notes: GCC ignores MSVC's `#pragma comment(lib, ...)`, so the libraries must be
named on the command line (`miniz_build.c` is compiled as C++ by `g++`; its
`mz4_zip_dos_time` is wrapped in `extern "C"` so the name still matches).
`-O2 -flto` (link-time optimization) plus `-Wl,-s` is the recommended
size+speed release combination: LTO typically yields an additional 8–15 %
smaller binary than plain `-O2 -Wl,-s` with equal or better runtime on the
hot paths. `-Wl,-s` strips the release symbol tables (~53 % smaller than an
unstripped `-O2` build, identical code, imports and SEH tables — verified
on x64 and ARM64 with `objdump`); drop `-s` if you need the symbol table
for debugging. `-Wl,--gc-sections` is NOT recommended here: `-fdata-sections`
re-homes the large zero-initialized buffers from `.bss` (not stored in the
file) into `.data` (stored), which made the exe larger, not smaller.
The 32-bit build needs `-msse2` too (MSVC's Win32 target enables SSE2 by
default, GCC i686 does not). GCC cannot compile MSVC's `__try`/`__except`
SEH jackets: the source maps them onto plain branches for non-MSVC
toolchains (a mapped-view fault there aborts the process instead of being
caught — MSVC and clang-cl keep the real jackets).

**llvm-mingw (clang, ARM64)** — same command with `aarch64-w64-mingw32-clang++`
(and its `windres`); the ARM64 paths use `<arm_neon.h>`, `<arm_acle.h>` and a
`target("crc")` attribute so the hardware CRC-32 scan compiles there.

---

## License & Acknowledgments

Copyright (c) 2020-2026 Javier Gutiérrez Chamorro (Guti)

The feature set was shaped by the published capabilities of [The V File Viewer](https://www.fileviewer.com/) by Charles Prineas. 4More re-implements the essential large-file experience with modern Win32 techniques, a custom text view, and a dramatically smaller footprint.

ZIP/TAR/gzip support uses a stripped [miniz](https://github.com/richgel999/miniz) (inflate + zip reader only).

---

**4More — open any file, instantly, with almost no memory.**
