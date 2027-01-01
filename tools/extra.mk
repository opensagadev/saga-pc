# The targets that only this game has. tools/decomp-tools/annotated/game.mk includes this file.
REFERENCES := saga

# the program that run and check-warnings are about: Matching, or Debug (docs/build-kinds.md)
BUILD_KIND ?= Matching
PROGRAM := build/LEGOStarWarsSaga$(if $(filter Debug,$(BUILD_KIND)),_debug).exe

# the same code with diagnostics: build/LEGOStarWarsSaga_debug.exe
Debug:
	tools/decomp-tools/decomp.py link --build Debug

run: $(if $(filter Debug,$(BUILD_KIND)),Debug,link)
	cd res && WINEPREFIX="$(CURDIR)/build/tools/wine" WINEDEBUG=-all WINEDLLOVERRIDES="winemenubuilder.exe=d" wine ../$(PROGRAM)

# starts the Debug program and waits for the title screen; it needs the game's data, Wine and a display
smoke: Debug
	python3 tools/smoke.py

test:
	python3 -m unittest discover -s tools/tests -p 'test_*.py'

# a scan fails when its count is above its ceiling in config/
check-scans: check-game
check-game:
	python3 tools/check.py
	tools/decomp-tools/decomp.py declscan --check
	tools/decomp-tools/decomp.py castscan --check
	tools/decomp-tools/decomp.py literalscan --check
	tools/decomp-tools/decomp.py layoutcheck
	tools/decomp-tools/decomp.py standalone --check

# the symbols and relocations of the objects, against config/symbols.csv; the alignment of what SSE code reads
check-objects: link
	python3 tools/check.py --objects
	python3 tools/sse_align.py

# the compiler's warnings, against config/warning-budget.json
check-warnings:
	python3 tools/msvcwarn.py $(BUILD_KIND)

lower-warning-budget:
	python3 tools/msvcwarn.py $(BUILD_KIND) --write-budget

clean: clean-debug
clean-debug:
	rm -rf build/Debug build/LEGOStarWarsSaga_debug.* build/saga_debug_capture.*

.PHONY: Debug run smoke test check-game check-objects check-warnings lower-warning-budget clean-debug
