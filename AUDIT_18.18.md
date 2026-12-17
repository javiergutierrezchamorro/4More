# 4More 18.18 — fourth full sweep: the five field-reported regressions (Edit dead, Mode dead, CSV menus, F3→image)

## Scope

18.17 compiled and shipped; running it surfaced five regressions. This pass
fixes exactly those, verified against the real call sites, and re-runs the
scripted dead-code sweep over the resulting tree. Method as before: no finding
is trusted until its callers, its state flags and its one-shot discipline have
been read.

The unifying defect behind four of the five reports is **one-way gray**:
`MenuGrayAllGrayPopups` (15.02) grays any popup whose children are all grayed
and deliberately NEVER re-enables ("Gray-ONLY: it never re-enables, so the
per-popup holds … keep their say"). The design is sound ONLY while every popup
that can go all-gray also has a hold that re-enables it. Four popups had no
hold and could go all-gray; once grayed they stayed dead for the rest of the
session. The fifth report (F3→image) is a detection-path gap.

## 1) Errors detected and corrected

### The Edit menu went dead for the whole session

"Ese elemento de menú se ha quedado sin opciones. Se ha perdido todo: Copy,
Paste..." — reproduced from the code: with no content every Edit child is
gated (`ID_COPY` bSel, the copy-as family bSel&&bHex, Select All / Find / Find
More / bookmarks bContent), so the 15.02 pass grayed the Edit popup on the
BAR. A grayed menu-bar item does not open. Nothing ever re-enabled it: the
existing holds cover Edit's INNER popups only (Copy Advanced via
ID_COPY_APPEND, Find More via ID_FINDNEXT, Bookmarks via ID_EDIT_NEXTBOOKMARK),
the passes never re-enable, and `UpdateMenuEnable` runs on WM_INITMENUPOPUP /
tab refresh / Preferences — none of which touches a BAR item that has no
hold. Loading a file re-enabled the CHILDREN but the popup itself stayed dead.
Fix: the popup that directly holds `ID_COPY` IS Edit — a hold on `bContent`
(the gate shared by its non-selection items) re-enables it the moment content
exists and keeps the gray-with-no-content intent.

### View > Mode grayed forever ("debería estar siempre activado")

Every Mode item was gated on `bBytes`; with no content the popup went
all-gray and the pass grayed it — one-way, so the mode picker stayed dead even
after a file was open again (a Lister session leaves exactly that state: the
frozen doc frees the bytes, Mode grays, F3 back into a file never un-grays).
Fix: the display mode is viewer STATE, not a content-dependent command —
`ID_VIEW_MODE_TEXT`, `ID_VIEW_HEX`, `ID_VIEW_CSV` are enabled unconditionally,
`ID_VIEW_IMAGE` keeps only the Lister refusal (15.02: the Lister preview
cannot show an image view; its handler already refuses politely). Safety
verified: with no content `ApplyView` early-outs to an empty view
(SEH-jacketed), the marks ride `UpdateViewMenu`, and `ApplyCsvMode(true)` on
an empty viewer flashes "No text to format as CSV" instead of parsing garbage.

### CSV Columns half-alive outside CSV mode ("sólo en modo CSV")

Sort / Filter / Clear were gated on `g_bCsvMode && g_csvValid`, but
`ID_CSV_NUMFMT` (F9) had NO gate in `UpdateMenuEnable` — an enabled child in
every state, so the 15.02 pass could never gray the popup and the user saw an
active CSV Columns menu in text/hex/image views. Fix: NUMFMT rides the
F6/F7/F8 gate (the mode implies validity: every failed CSV path resets
`g_bCsvMode`), and the popup itself gets a hold on `g_bCsvMode` — active in
CSV mode (Header stays usable even on an unparsable table), gray everywhere
else.

### Export CSV View never gated ("sólo en modo CSV")

`ID_CSV_EXPORT_VIEW` appeared in no enable list at all — always enabled,
offering to "export the CSV view" of a hex dump or plain text (the handler
refused politely; the menu lied). Fix: gated on `g_bCsvMode && g_csvValid`,
matching its handler's own guard.

### F3 regression: "siempre es ver como archivo, no como imagen"

F3 (Lister / ZIP member — the loop keydown 9.15, the `ID_FINDNEXT`
accelerator 9.12 and both "View as file\tF3" context items) landed in the
detection chain, whose first branch sends `ImageLooksLikeImage` to
`VIEW_IMAGE` — contradicting everything else F3 stands for (raw bytes, no
interpretation: skip archive list since 10.10, skip IFilter since 14.20).
Fix: a fourth F3 one-shot, `g_bLoadSkipImage`, armed at every F3 entry point
and consumed like its siblings:
- armed in `ListerViewSelected` (single point for its three callers) and at
  the three ZIP entry points;
- consumed by `LoadFile` into the load job (`LoadJob::bSkipImage` →
  `StartAsyncLoad` → `BeginLoadJob`), so early returns forget it exactly like
  `bSkipArc`/`bSkipIFl` (the 18.16 one-shot discipline);
- consumed by `ZipStartExtract` into `ZipExtractJob::bSkipImage` (the worker
  reads the JOB field at detect time, never the live global);
- `DetectDefaultView` grew a `bSkipImage` parameter that skips the image
  probe — text/hex detection decides, so a JPEG opens as hex, an SVG payload
  as text;
- cleared at every one-shot discipline point (ResetViewer, ZipTeardownAll ×2,
  EnterZipMode, ZipStartExtract early returns, ListerOpenSelected, both
  Lister sibling walks, ZipViewSibling, the Enter/Space member keydown, the
  ZIP list-view Enter keydown and the ZIP context "Open") so Enter/Space
  semantics keep auto-detecting images;
- NOT carried by TabDoc: 18.17 removed `TabDoc::bLoadSkipArchive` with the
  argument that a one-shot armed immediately before a synchronous LoadFile is
  consumed in its prologue before any pump can run — `g_bLoadSkipImage` has
  exactly that shape, so it stays out of the freeze/restore pair.
A suppressed image member now also builds the 15.12 text package (its view is
text/hex), so the delivery stays O(1) like any other F3 member.

### Same family, found while fixing (not field-reported)

- **Syntax Highlight popup could stay grayed**: items gated on
  `bContent && !bHex` but no popup hold — one hex visit grayed it for good.
  Hold with the items' own gate.
- **Structured (inside Mode) could stay grayed**: page-shape gated items, no
  hold — a hex/image page grayed the popup and a later JSON/XML page never
  brought it back. Hold with the union of the two items' gates.

## 2) Regressions detected and corrected

The five field reports above ARE the regressions. No further regressions
found: the scripted sweep and the call-site review over the fixed tree
produced no new candidates.

## 3) Debug dead code / dead variables

Scripted sweep (statics, globals, resource IDs, forward declarations, debug
leftovers) over the resulting tree: the `refs==defs` statics are
thread/dialog procs passed as function pointers (verified again);
`s_dpi` is a lambda-initialized local static returned by `DlgFontDpi` (read);
no `OutputDebugString`, no `_DEBUG` blocks, no TODO/FIXME/XXX leftovers, no
write-only globals, no unused resource IDs. Nothing to delete.

## 4) Unused code / called-but-useless functions

- No new dead code. `ZipExtIsArchive` / `ZipLooksLikeZip` are cross-TU
  publics (called from 4More.cpp), not statics; `ZipClose`/`DecFmtName` ride
  4MoreZip.h / 4MoreDecode.h in the user's tree.
- `ID_CSV_NUMFMT`'s menu entry was called-but-stateless (it never reflected
  state) — now it drives real state.

## 5) Simplification and unification

- The Structured item/hold block computes `bJsonOk` / `bXmlOk` ONCE and
  drives both the item states and the popup hold from the same two booleans
  (the naive fix re-ran both sniffs: 2x the probes per View-menu open; on a
  space-padded page `TreeSkipWs` walks the leading whitespace, so the probes
  are not provably O(1) on adversarial input). Same verdict, half the work.
- `DetectDefaultView` carries the no-image rule in one parameter instead of
  caller-side special cases at its two call sites.
- The F3 no-image one-shot reuses the established one-shot family shape
  (arm → capture in the entry point → carry on the JOB → clear at every
  discipline point) instead of a new mechanism.

## 6) Performance (x86 / x64 / ARM64)

- Menu opens do strictly no more work than 18.17 (and two sniffs less per
  View-menu open than the naive hold would have cost); `UpdateMenuEnable`
  gained a handful of `EnableMenuItem` calls — O(popups) of user32 calls,
  same class as before.
- The F3 path adds one bool copy into the job — nothing measurable.
- No data-structure or loop changes elsewhere; the architecture notes from
  18.16/18.17 (8-byte-first struct ordering, no per-byte interlocked ops,
  SEH coverage) stand. No hot loop touched.

## 7) Deliverable

`4More_18.18_modified_files.zip` — the changed files only (delivery subset;
the untouched headers/miniz/INI/ico/sln stay from the local tree):
- `4More.cpp` — menu holds/gates, F3 no-image plumbing, version 18.18
- `4More.rc`, `resource.h`, `4More.manifest`, `4More.vcxproj`, `_DoIt.bat` — version bump
- `README.md` (headline), `AUDIT_18.18.md` (this file)

## Rejected findings (verified, not fixed)

- Graying Edit with no content is deliberate (the 15.02 all-gray intent);
  the fix re-enables with content instead of keeping Edit permanently lit.
- Carrying `g_bLoadSkipImage` in TabDoc was rejected on the 18.17 rationale
  (a one-shot consumed synchronously can never be true at freeze time).
- The remaining one-shot clear sites keep their inline form (per-site
  comments document WHY each context drops the intent); a shared helper
  would hide that reasoning without removing the sites.
