# 4More

**The lightweight, high-speed, read-only file viewer for Windows.** (v12.01)

Open any file — from a 100-byte note to a multi-hundred-gigabyte log — instantly, with almost no memory, zero freezes, and zero dependencies.  
4More is a pure Win32 viewer: one small executable, no MFC, no .NET, no runtime redistributables. It shows text in every common encoding and classic hexadecimal dumps, keeps memory strictly bounded, and never blocks the UI while reading.

<img width="1426" height="746" alt="image" src="https://github.com/user-attachments/assets/3d223270-2635-4b58-b6ef-c751fa430bd5" />


```
4More file.txt            open a file
dir | 4More               view a command’s output (stdin)
4More huge.log /hex       open in hexadecimal
4More app.log /tail       follow a growing log, like tail -f
4More app.log +120        start at line 120
4More data.json           open as a flattened table
4More customers.dbf       open a dBase table
4More archive.tar.gz      list archive members (like ZIP)
```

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
- ANSI (system + extra CPs), UTF-8/16/32 LE/BE, EBCDIC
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

| Switch | Effect |
|--------|--------|
| `/hex` | Open in hexadecimal |
| `/utf8` `/utf16` `/ansi` … | Force encoding |
| `/csv` | Format page as table after load |
| `/tail` | Follow file growth |
| `+N` | Start at line N |
| `/goto:OFFSET` | Start at byte offset |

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
| `Ctrl+T` | Tail |
| `Ctrl+E` | Export |
| `Space` / `Backspace` | Next / previous sibling; inside archive: next / prev member |
| `Esc` | Cancel; archive member → list; list → Lister |

---

## Building

Sources: `4More.cpp`, `4More.h`, `4MoreZip.cpp` / `4MoreZip.h`, `miniz_build.c` (pulls `miniz_config.h` then `miniz.c` — do **not** compile `miniz.c` alone), `resource.h`, `4More.rc`, `4More.manifest`.

**Visual Studio (MSVC, C++20)**  
Win32 project, platforms Win32 / x64 / ARM64. *Generate Manifest = No* so the `.rc` manifest is used. Static CRT, `/utf-8`, `_WIN32_WINNT=0x0600`.

**MinGW-w64**

```bash
windres 4More.rc rsrc.o
g++ -O2 -std=c++20 -municode -mwindows -D_WIN32_WINNT=0x0600 \
    4More.cpp 4MoreZip.cpp miniz_build.c rsrc.o -o 4More.exe
```

---

## License & Acknowledgments

Copyright (c) 2020-2026 Javier Gutiérrez Chamorro (Guti)

The feature set was shaped by the published capabilities of [The V File Viewer](https://www.fileviewer.com/) by Charles Prineas. 4More re-implements the essential large-file experience with modern Win32 techniques, a custom text view, and a dramatically smaller footprint.

ZIP/TAR/gzip support uses a stripped [miniz](https://github.com/richgel999/miniz) (inflate + zip reader only).

---

**4More — open any file, instantly, with almost no memory.**
