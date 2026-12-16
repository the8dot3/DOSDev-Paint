@ECHO OFF
REM DOSDev Paint, built in DOS with DJGPP (in the DOSDev Workbench).
gcc -Wall -O2 -o DP.EXE -x c MAIN.C DOC.C FORMATS.C ART.C DL.C DLTKG.C TKG.C TKGDOS.C -x none -lm
