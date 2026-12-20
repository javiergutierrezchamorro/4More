# AGENTS.md

## Project overview
4More is a fast Windows readonly file viewer designed to view and preview files of any size. Basic formats are text and hex with almost unlimited size, and additionaly it supports CSV/TSV, images and text extraction.
Support for files inside ZIP, GZ and TAR is transparent, and handled on the fly without extracting them to disk.
It adds charset encoding conversions as well as a ton of other small features.

## Code style
Code should be C++ code. Focus is placed in error free, simple, fast and compact avoiding external dependencies when possible other than MINIZ (https://github.com/richgel999/miniz)
Source is built with latest Visual C++ 2026 compiler for x86, x64 and ARM plattforms.

## Boundaries
Never commit .env or secrets.
