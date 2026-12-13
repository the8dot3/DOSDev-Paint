CC = i586-pc-msdosdjgpp-gcc
DP.EXE: Makefile MAIN.C ART.C ART.H GFX.C GFX.H
	$(CC) -Wall -Wextra -O2 -o DP.exe -x c MAIN.C ART.C GFX.C -x none -lm
	mv -f DP.exe DP.EXE
build/files: ART.C ART.H tests/FILES.C
	mkdir -p build
	gcc -std=c99 -Wall -Wextra -Werror -I. -o $@ -x c ART.C tests/FILES.C
.PHONY: test
test: build/files
	python3 tests/check.py

.PHONY: package
package: DP.EXE test
	python3 package.py
