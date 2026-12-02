# 4More

**The lightweight, high-speed, read-only file viewer for Windows.**

Open any file — from a 100-byte note to a multi-hundred-gigabyte log — instantly, with almost no memory, zero freezes, and zero dependencies.  
4More is a pure Win32 viewer: one small executable, no MFC, no .NET, no runtime redistributables. It shows text in every common encoding and classic hexadecimal dumps, keeps memory strictly bounded, and never blocks the UI while reading.

```
4More file.txt            open a file
dir | 4More               view a command’s output (stdin)
4More huge.log /hex       open in hexadecimal
4More app.log /tail       follow a growing log, like tail -f
4More app.log +120        start at line 120
```

<img width="1426" height="746" alt="image" src="https://github.com/user-attachments/assets/a8d290d1-072f-49a1-8d6e-3f16f7e9197c" />


---

## Why 4More?

- **Any size, constant memory.** Files of tens or hundreds of gigabytes open as fast as a small text file. Only a bounded *page* is loaded into memory; the rest of the file stays on disk.
- **Never freezes.** Loading, decoding, searching the whole file, comparing two files and “Find in Files” all run on worker threads. The window stays responsive.
- **True multi-encoding.** ANSI (any Windows code page), UTF-8, UTF-16 LE/BE, UTF-32 LE/BE, EBCDIC, CSV/TSV tables and a full hexadecimal dump with configurable layout.
- **Portable & tiny.** One .exe + optional .ini next to it. No installation, no registry pollution, no external DLLs.
- **Professional features without the bloat.** Bookmarks, whole-file find, regex, filter lines, highlight matches, data inspector, export, multi-format “Copy as…”, file compare, Find in Files, tail, freeze columns, themes, and more.

Inspired by the classic V File Viewer, 4More delivers the essential large-file experience in a fraction of the size, fully open-source and free.

---

## Limits (Build 9.09)

4More never tries to load an entire huge file into memory. Everything is paged.

| Resource                        | x86 (32-bit)      | x64 / ARM64        | Notes |
|--------------------------------|-------------------|--------------------|-------|
| **Text page size**             | 32 MB             | **128 MB**         | Source bytes of the current page (ANSI / UTF-8 / UTF-16 / UTF-32 / EBCDIC / CSV) |
| **Hex page size**              | 8 MB              | **32 MB**          | Raw bytes shown in the hexadecimal dump |
| **File size**                  | Unlimited         | Unlimited          | 64-bit offsets; any file that fits on disk |
| **Detection window**           | 64 KB             | 64 KB              | Bytes read before deciding encoding |
| **Read chunk**                 | 4 MB              | 8 MB               | Internal I/O block size |
| **Find-in-Files buffer**       | 2 MB per file     | 2 MB per file      | Soft cap per scanned file |
| **Compare differences**        | 10 000 hits       | 10 000 hits        | Maximum reported differences |
| **Find All / regex matches**   | 4 000 000         | 4 000 000          | Safety cap on the visible page |
| **Copy-as (C/ASM/PHP/…)**      | 8 MB selection    | **32 MB** selection | Maximum range that can be exported as source code (same as the hex page) |
| **Recent files**               | 10                | 10                 | MRU list |
| **Freeze columns**             | 0–200             | 0–200              | Columns kept fixed while scrolling horizontally |
| **Fixed wrap width**           | 10–10 000 cols    | 10–10 000 cols     | 0 = wrap to window |
| **Tab width**                  | 1–16              | 1–16               | Columns per tab stop |
| **Hex bytes per line**         | 8 / 16 / 32       | 8 / 16 / 32        | Configurable layout |
| **Hex grouping**               | 1 / 2 / 4 / 8     | 1 / 2 / 4 / 8      | Bytes grouped together |

Memory usage is essentially the size of the current page (plus a modest line-index and GDI working set). A 128 MB text page on x64 typically needs a few hundred megabytes of RAM at peak; smaller pages use correspondingly less. Out-of-memory conditions are reported cleanly and never crash the process.

---

## System Requirements

### Software
- **Windows Vista** or later (Windows 7 / 8 / 8.1 / 10 / 11 fully supported)
- 32-bit (x86), 64-bit (x64) or **ARM64** edition (Windows on ARM)
- No additional runtimes, Visual C++ redistributables or .NET required
- Common Controls 6.0 (provided by the embedded manifest)
- Alternate Data Streams listing requires Windows Vista or later
- Prefetch hints use `PrefetchVirtualMemory` when available (Windows 8+); older systems simply skip the optimisation
- System dark-mode detection requires Windows 10+; on Vista / 7 / 8 the viewer falls back to the light theme (or the forced Light/Dark choice)

### Hardware
- Any CPU that can run Windows Vista
- A few tens of megabytes of free RAM for normal use; several hundred megabytes recommended when working with the largest x64 text pages
- Disk space only for the executable itself (~1–2 MB)

The program is fully DPI-aware and works correctly on multi-monitor setups, including monitors placed to the left of or above the primary display.

---

## Features at a glance

### Speed & memory
- Instant open of files of any size
- Asynchronous two-phase loading (64 KB detection → bounded page)
- Worker-thread decoding, CRLF normalisation and line-index construction
- Optional read-ahead / prefetch of neighbouring pages

### Views & encodings
- Text, Hexadecimal, CSV/TSV table (`.csv` / `.tsv` files open as a table automatically)
- Syntax highlighting for 17 languages (View > Syntax; auto by extension): comments (line/block, per-language), strings & char literals (CR/LF-bounded), numbers (hex `0x`, binary `0b`, octal `0o`, exponents, separators, suffixes `UL`/`f`/`n`/`j`/`u8`, Pascal `$FF`/`#13`, VB `&HFF`), keywords per language, C preprocessor lines, HTML attributes & entities, ISO timestamps in logs
- ANSI (system or any of 21 extra code pages), UTF-8, UTF-16 LE/BE, UTF-32 LE/BE, EBCDIC
- Automatic BOM + statistical detection; manual override at any time
- Configurable hex layout (bytes/line + grouping)
- Show whitespace, greenbar, ruler, highlight current line, freeze columns

### Navigation & search
- Go To line or absolute byte offset (decimal, hex, %, relative)
- Find / Find Next / Find Previous / Find All (plain or regular expression)
- Whole-file Find that continues past the current page on a background thread
- Find Bytes (raw binary pattern) across the entire file
- Find in Files (folder + optional sub-folders)
- Bookmarks with next/previous
- Filter Lines (show only matching lines while keeping original line numbers)
- Highlight all matches on the visible page

### File tools
- **ZIP browse** (9.00; Space/Bksp walk members — past the last member Space opens the next sibling `.zip`; past the first member Bksp opens the previous sibling `.zip` with its LAST member selected; ESC from a member returns to the archive list, ESC from the list closes the ZIP and returns to the parent Lister with the archive selected; miniz via `miniz_build.c` + `miniz_config.h`, `miniz.c` untouched): open `.zip` / `.jar` / Office Open XML / …, list entries, view a member in memory (no extract to disk, no DLL)
- **Lister** (directory browser, `Ctrl+L`): coloured title, key hints, sortable column header (▲/▼), folder / archive / tag markers, ISO dates, thousands separators, footer summary. `F6` / `F7` / `F8` sort by Name / Size / Date (same key again reverses), `F5` refreshes, `F` filters the files by mask (`*.cpp;*.h`, or plain text to match anywhere; folders always show), the key hints are drawn in bold, the Lister never shows a line-number column, `Enter` / `Space` open, `Ins` tags (and steps down), `/` tags by regex, `Bksp` or the `..` row goes to the parent folder (which stays selected), `PgUp`/`PgDn` move one screen. Names are kept in one pool, so a folder with 100 000 entries needs a few MB, not 50 Archives (`.zip`, `.jar`, `.apk`, `.cbz`, `.nupkg`, `.whl`, `.wsz`, `.zipx`) are marked and grouped like folders (`<ZIP>`)
- **CSV / TSV table**: real field parser (quotes, `""`, line breaks inside quotes), coloured header row, rule line, column separators, numeric columns right-aligned. The column under the caret drives the commands: `F6` sorts (ascending, descending, off; numeric-aware), `F7` filters (case-insensitive substring, `!text` excludes), `F8` clears both. *View > CSV Columns* also has *First Row is Header*
- Tail File (follow growing logs)
- Export current page, selection or whole file (UTF-8)
- File Compare (byte or line mode) with navigable difference list
- Properties + multi-hash (CRC-32, SHA-256 via BCrypt)
- Character / byte inspector at caret
- Statistics (lines, longest line, words, characters)
- Copy as C array, Base64, ASM, PHP, JavaScript, Python
- Alternate Data Streams browser
- Split View (second instance)

### Usability
- Recent Files (10 entries, including clipboard and stdin)
- Themes: Auto / Light / Dark / Borland (classic blue DOS editor)
- Portable INI next to the executable
- Full keyboard navigation and a rich set of accelerators
- Status bar with regional number formatting, selection length, file percentage, encoding, etc.

---

## Command line

```
4More [file] [/hex] [/utf8] [/unicode] [/utf16be] [/utf32] [/utf32be]
      [/ebcdic] [/ansi] [/cp:N] [/tail] [/wrap] [/lines] [/ws] [/csv]
      [/freeze:N] [/find:text] [/regex] [/goto:N] [+N]
      [/dark] [/light] [/borland]
```

| Switch          | Effect |
|-----------------|--------|
| *(none)*        | First non-switch argument is opened; otherwise stdin is tried |
| `/hex` …        | Force initial view / encoding |
| `/cp:N`         | Force a specific ANSI code page |
| `/tail`         | Start with Tail File armed |
| `/wrap`         | Start with word wrap on |
| `/lines`        | Start with line-number gutter on |
| `/ws`           | Show whitespace |
| `/csv`          | Format the page as a CSV/TSV table after load |
| `/freeze:N`     | Keep N columns fixed while scrolling (0–200) |
| `/find:text`    | Seed the Find pattern |
| `/regex`        | Find uses regular expressions |
| `/goto:N`       | Go to absolute byte offset after load (decimal or `0x` hex) |
| `+N`            | Go to line N after load (`4More +120 app.log`) |
| `/dark` `/light` `/borland` | Force theme |

Switches also accept a leading `-`.

---

## Keyboard shortcuts (selection)

| Key                    | Action |
|------------------------|--------|
| `Ctrl+O`               | Open… |
| `Ctrl+F` / `F3`        | Find / Find Next |
| `Shift+F3`             | Find Previous |
| `Ctrl+Shift+F3`        | Find All |
| `Ctrl+Shift+F`         | Find Bytes in the whole file |
| `Ctrl+G`               | Go To |
| `Ctrl+PgDn` / `PgUp`   | Next / previous page |
| `Ctrl+Home` / `End`    | First / last page of the file |
| `F5`                   | Refresh (Lister: rescan the folder) |
| `F6` / `F7` / `F8`     | Lister: sort by Name / Size / Date. CSV table: sort / filter / clear on the caret column |
| `Ctrl+T`               | Toggle Tail |
| `F2` / `Shift+F2` / `Ctrl+F2` | Toggle / next / previous bookmark |
| `Ctrl+E`               | Export |
| `Ctrl+Q`               | Character at Caret |
| `Ctrl+Shift+G`         | Filter Lines |
| `Ctrl+Shift+H`         | Properties |
| `F4` / `Shift+F4`      | Next / previous Compare difference |
| `Ctrl++` / `Ctrl+-`    | Font size |
| `Home` / `End`         | Start / end of the file (same as Ctrl+Home / Ctrl+End) |
| `Space` / `Backspace`  | Next / previous sibling file; inside a ZIP member: next/prev member (past the last → next `.zip`; past the first → previous `.zip` with its last member selected) |
| `Esc`                  | Cancel long op; ZIP member → archive list; ZIP list → parent Lister; else Lister/exit |

---

## Building

Sources: `4More.cpp`, `4More.h`, `4MoreZip.cpp` / `4MoreZip.h`, `miniz_build.c` (pulls `miniz_config.h` then `miniz.c` — do not compile `miniz.c` alone), `resource.h`, `4More.rc`, `4More.manifest` (+ optional icons).

**Visual Studio (MSVC, C++20)**  
Plain Win32 project with Win32 / x64 / ARM64 platforms. Set *Generate Manifest = No* (`/MANIFEST:NO`) so the embedded manifest from the `.rc` is used. Toolset v143/v145, static CRT, `/utf-8`.  
Target: `_WIN32_WINNT=0x0600` (Windows Vista). ARM64 uses the same page-size limits as x64; SSE2 code is compiled out automatically.

**MinGW-w64**

```bash
windres 4More.rc rsrc.o
g++ -O2 -std=c++20 -municode -mwindows -D_WIN32_WINNT=0x0600 4More.cpp 4MoreZip.cpp miniz_build.c rsrc.o -o 4More.exe
```

Win32, x64 and **ARM64** builds are fully supported (Visual Studio with the ARM64 toolchain installed for the latter).

---

## License & Acknowledgments

Copyright (c) 2020-2026 Javier Gutiérrez Chamorro (Guti)

The feature set was shaped by the published capabilities of [The V File Viewer](https://www.fileviewer.com/) by Charles Prineas. 4More re-implements the essential large-file experience with modern Win32 techniques, a custom text view, and a dramatically smaller footprint.

---

**4More — open any file, instantly, with almost no memory.**
