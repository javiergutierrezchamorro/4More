# 4More

**The lightweight, high-speed, read-only file viewer for Windows.**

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

## Highlights (build 10.39)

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
