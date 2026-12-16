# DOSDev Paint, built from Linux with DJGPP's cross compiler.
#   make          DP.EXE
#   make test     the tests, on Linux (needs gcc and python3)
#   make package  both, then build/dp.ddev, a package DOSDev can add
# GCC takes a file ending in .C for C++, so -x c says these are C.
CC  = i586-pc-msdosdjgpp-gcc
SRC = MAIN.C DOC.C FORMATS.C ART.C DL.C DLTKG.C TKG.C TKGDOS.C
HDR = DOC.H FORMATS.H ART.H DL.H DLTKG.H TKG.H TK.H

DP.EXE: Makefile $(SRC) $(HDR)
	$(CC) -Wall -Wextra -Wno-missing-field-initializers -O2 -o DP.exe -x c $(SRC) -x none -lm
	mv -f DP.exe DP.EXE

# The tests run on Linux. TKGHOST.C stands in for TKGDOS.C: a pretend
# machine that plays a script of keys and mouse presses.
HOST = gcc -std=gnu99 -Wall -Wextra -Wno-missing-field-initializers -g -I. -Itests

build/files: ART.C ART.H tests/FILES.C
	mkdir -p build
	gcc -std=c99 -Wall -Wextra -Werror -I. -o $@ -x c ART.C tests/FILES.C

build/doctest: DOC.C FORMATS.C ART.C DOC.H FORMATS.H ART.H tests/DOCTEST.C
	mkdir -p build
	$(HOST) -o $@ -x c DOC.C FORMATS.C ART.C tests/DOCTEST.C -x none -lm

build/uitest: $(SRC) $(HDR) tests/UITEST.C tests/TKGHOST.C tests/TKGHOST.H
	mkdir -p build
	$(HOST) -Dmain=dp_main -c -o build/main.o -x c MAIN.C
	$(HOST) -o $@ -x c DOC.C FORMATS.C ART.C DL.C DLTKG.C TKG.C tests/TKGHOST.C tests/UITEST.C -x none build/main.o -lm

.PHONY: test package
test: build/files build/doctest build/uitest
	python3 tests/check.py
	rm -rf build/t1 build/t2
	mkdir -p build/t1 build/t2
	cd build/t1 && ../doctest
	cd build/t2 && ../uitest

package: DP.EXE test
	python3 package.py
