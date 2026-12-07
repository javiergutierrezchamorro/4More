@ECHO OFF
SET U=D:\FICHEROS\UTIL
COPY /Y Release\4More.exe 4More32.exe >NUL
COPY /Y x64\Release\4More.exe 4More64.exe >NUL
COPY /Y ARM64\Release\4More.exe 4MoreA64.exe >NUL
FOR %%F IN (4More32 4More64 4MoreA64) DO %U%\UPX --ultra-brute --no-lzma --overlay=strip %%F.exe
IF EXIST 4More.zip DEL 4More.zip
%U%\KZIP 4More.zip 4More32.exe 4More64.exe 4MoreA64.exe
