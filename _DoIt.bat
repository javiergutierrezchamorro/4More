@ECHO OFF
REM 4More Build 18.33 - local packager, mirrors .github/workflows/build.yml
REM (UPX --ultra-brute --no-lzma --overlay=strip + 7z ZIP at max Deflate:
REM  -mx=9 -mfb=258 -mm=Deflate. -md/-ms are NOT valid for zip: Deflate has a
REM  fixed 32K window. When 7-Zip is not installed the old KZIP path runs.)
SET U=D:\FICHEROS\UTIL
DEL /Q 4More32.exe 4More64.exe 4MoreA64.exe 2>NUL
COPY /Y Release\4More.exe 4More32.exe >NUL
COPY /Y x64\Release\4More.exe 4More64.exe >NUL
COPY /Y ARM64\Release\4More.exe 4MoreA64.exe >NUL
FOR %%F IN (4More32 4More64 4MoreA64) DO %U%\UPX --ultra-brute --no-lzma --overlay=strip %%F.exe
IF EXIST 4More.zip DEL 4More.zip
WHERE 7Z >NUL 2>NUL
IF NOT ERRORLEVEL 1 (
  7Z a -tzip -mx=9 -mfb=258 -mm=Deflate 4More.zip 4More32.exe 4More64.exe 4MoreA64.exe 4More-*.ini CHANGES*.md >NUL
) ELSE (
  REM 18.16: same payload as the 7-Zip path - the catalogue INIs and the
  REM change notes are part of the distribution ZIP.
  %U%\KZIP 4More.zip 4More32.exe 4More64.exe 4MoreA64.exe 4More-*.ini CHANGES*.md
)
