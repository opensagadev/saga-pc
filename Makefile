PYTHON ?= python3
# The libclang scans run with SAGA_CLANG_PYTHON when it is set: an interpreter whose libclang is the pinned 18.
CLANG_PYTHON ?= $(or $(SAGA_CLANG_PYTHON),$(PYTHON))
BUILD_KIND ?= Matching

ifeq ($(BUILD_KIND),Matching)
OBJ_DIR := build/obj
EXE := build/LEGOStarWarsSaga.exe
STRICT_EXE := build/strict/LEGOStarWarsSaga.strict.exe
else ifeq ($(BUILD_KIND),Debug)
OBJ_DIR := build/Debug/obj
EXE := build/LEGOStarWarsSaga_debug.exe
STRICT_EXE := build/Debug/LEGOStarWarsSaga.strict_debug.exe
DIAGNOSTIC_OBJECTS := build/Debug/stream_capture.obj build/Debug/log.obj build/Debug/sound_monitor.obj build/Debug/crash_diagnostics.obj build/Debug/skin_trace.obj build/Debug/skin_trace_windows.obj
DEBUG_CAPTURE_HELPER := build/saga_debug_capture.exe
DEBUG_STRICT_CAPTURE_HELPER := build/Debug/saga_debug_capture.exe
ifneq ($(filter match diff check check-objects,$(MAKECMDGOALS)),)
$(error Matching comparisons require BUILD_KIND=Matching; Debug artifacts are never comparison inputs)
endif
else
$(error BUILD_KIND must be Matching or Debug)
endif

# Parallelize object compilation by default; explicit -j still overrides.
MAKEFLAGS += -j$(shell nproc)
# No built-in rules: the EXE depends on the source directories, and a directory next to a same-named unit
# (src/gamelib/nuwind/ and nuwind.c) would otherwise match `%: %.c` and be "built" with the host cc.
MAKEFLAGS += -r
.SUFFIXES:

SOURCES := $(filter-out src/debug/sound_monitor.c src/debug/stream_capture.c src/debug/log_copier.c src/debug/log.c src/debug/crash_diagnostics.cpp src/debug/skin_trace.cpp src/debug/skin_trace_windows.cpp,$(shell find src -path src/lib -prune -o -type f \( -name '*.cpp' -o -name '*.c' \) -print | LC_ALL=C sort))
DEPENDENCY_SOURCES := $(shell $(PYTHON) tools/dependencies.py --sources)
DEPENDENCY_FILES := $(shell $(PYTHON) -c 'import json; print(" ".join("src/lib/ogg-vorbis/"+p for p in json.load(open("config/ogg-vorbis.json"))["files"]))')
SOURCE_DIRS := $(shell find src -path src/lib -prune -o -type d -print)
# The module headers (docs/codebase/headers.md), with the src/debug headers.
PROJECT_HEADERS := $(shell find src -path src/lib -prune -o -type f -name '*.h' -print | LC_ALL=C sort)
OBJECTS := $(patsubst src/%,$(OBJ_DIR)/%,$(SOURCES:.cpp=.obj))
OBJECTS := $(OBJECTS:.c=.obj)
OBJECTS += $(patsubst src/lib/ogg-vorbis/%,$(OBJ_DIR)/vendored/%,$(DEPENDENCY_SOURCES:.c=.obj))
# Two sources with one stem (nushaderobject.c and nushaderobject.cpp) would share an object: refuse.
DUPLICATE_OBJECTS := $(shell printf '%s\n' $(OBJECTS) | LC_ALL=C sort | uniq -d)
ifneq ($(DUPLICATE_OBJECTS),)
$(error Two sources compile to $(DUPLICATE_OBJECTS); give one of them another name)
endif

# Original Vorbis private headers/textual tables belong to these owners only.
VORBIS_HEADERS := $(filter %.h %.inc,$(DEPENDENCY_FILES))
ifneq ($(filter $(OBJ_DIR)/vendored/vorbis/%,$(OBJECTS)),)
$(filter $(OBJ_DIR)/vendored/vorbis/%,$(OBJECTS)): $(VORBIS_HEADERS)
endif
# Retail libvorbis was built without /GS: none of its functions carry a security
# cookie. vorbisfile keeps them, so it was built with the game's flags.
$(filter-out $(OBJ_DIR)/vendored/vorbis/vorbisfile.obj,$(filter $(OBJ_DIR)/vendored/vorbis/% $(OBJ_DIR)/vendored/vorbis_%,$(OBJECTS))): CXXFLAGS += /GS-
# The game links a prebuilt libvorbis compiled by Visual C++ 2005 RTM, not the SP1 compiler that
# built everything else (msvc8-rtm of the pinned toolchain). libogg was built with SP1.
RTM_OBJECTS := $(filter $(OBJ_DIR)/vendored/vorbis/% $(OBJ_DIR)/vendored/vorbis_%,$(OBJECTS))
$(RTM_OBJECTS): TOOLCHAIN := rtm
$(RTM_OBJECTS): TOOLCHAIN_DIR := build/tools/msvc8-rtm
$(filter $(OBJ_DIR)/nu2api/oggreader.obj $(OBJ_DIR)/nu2api/nustream.obj,$(OBJECTS)): $(VORBIS_HEADERS)
BINK_LIB := build/lib/imports/binkw32.lib
# DirectX SDK libraries, fetched with the toolchain. Beside the imports they hold code and data that the
# original links in: the error texts (DxErr9), the DirectInput data formats (dinput8) and the interface
# identifiers (dxguid).
DXSDK_LIB := build/tools/dxsdk/Lib/x86
D3DX_LIB := $(DXSDK_LIB)/d3dx9.lib
DSOUND_LIB := $(DXSDK_LIB)/dsound.lib
D3D9_LIB := $(DXSDK_LIB)/d3d9.lib
XINPUT_LIB := $(DXSDK_LIB)/XInput.lib
DXERR_LIB := $(DXSDK_LIB)/DxErr9.lib
DINPUT8_LIB := $(DXSDK_LIB)/dinput8.lib
DXGUID_LIB := $(DXSDK_LIB)/dxguid.lib
# Each object compiles against its own compiler's CRT and SDK headers (TOOLCHAIN_DIR is target-specific).
TOOLCHAIN_DIR := build/tools/msvc8
TOOLCHAIN_PINS := tools/decomp-tools/vc8/toolchain.json
CPPFLAGS = /Isrc /Isrc/lib/ogg-vorbis/vorbis /I$(TOOLCHAIN_DIR)/include /I$(TOOLCHAIN_DIR)/PlatformSDK/Include
CXXFLAGS := /nologo /c /O2 /Gy /GS /MT
LDFLAGS := /nologo /machine:x86 /subsystem:windows /incremental:no /manifest:no /opt:noref /opt:noicf
ifeq ($(BUILD_KIND),Debug)
CPPFLAGS += /DSAGA_DEBUG
CXXFLAGS += /Z7
# Wine can give GUI applications no stdout when launched from a terminal. Keep the
# native WinMain CRT path, but let the loader provide diagnostic console handles.
LDFLAGS := $(subst /subsystem:windows,/subsystem:console /entry:WinMainCRTStartup,$(LDFLAGS))
# Explicit /OPT defaults above prevent /DEBUG from changing native link optimization.
LDFLAGS += /DEBUG /MAP:build/Debug/LEGOStarWarsSaga_debug.map
LINK_OPTIONS :=
map_flag =
else
# The Matching executable also gets a map and, where the installation can write one, a PDB with
# public symbols, so a crash address resolves to a function. Objects stay free of debug records.
LDFLAGS += /DEBUG
# The debug record names the PDB as the original's does; a debugger also looks for that file name beside the executable.
LDFLAGS += /PDBALTPATH:'d:\Projects\GAME_SAGA\saga\PC_Release\LEGOStarWarsSaga.pdb'
LINK_OPTIONS := --optional-pdb
map_flag = /MAP:$(patsubst %.exe,%.map,$(1))
endif
# Each executable gets its own adjacent PDB, including link-strict.
pdb_flag = /PDB:$(patsubst %.exe,%.pdb,$(1))
# The icon and the Games Explorer files come from the original executable, so without it the game has no resources,
# and neither has it without Wine, in which the resource compiler runs.
# SAMPLE_RESOURCES=1 puts blank files of the same sizes in their place.
ORIGINAL_EXE := $(wildcard res/orig/LEGOStarWarsSaga.exe)
SAMPLE_RESOURCES ?=
RESOURCES := $(if $(SAMPLE_RESOURCES),build/resources/placeholder/saga.res,$(if $(and $(ORIGINAL_EXE),$(shell command -v wine)),build/resources/original/saga.res))
# The original's static libraries (LIBRARIES in tools/decomp.py). Nothing asks for the first two until the others are in, so the linker
# takes them on its second round.
FIRST_LIBS := stackallocator shader
MODULE_LIBS := $(patsubst %,build/lib/$(BUILD_KIND)/%.lib,$(FIRST_LIBS) $(filter-out $(FIRST_LIBS),$(shell $(PYTHON) tools/decomp.py linkorder --libraries)))
# Visual Studio's list of system libraries comes first; the linker goes round the list until nothing is missing.
# The original's library code, GUID tables and import tables stand in this order.
LDLIBS := kernel32.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib $(abspath $(MODULE_LIBS)) libcpmt.lib libcmt.lib $(abspath $(D3DX_LIB)) $(abspath $(D3D9_LIB)) $(abspath $(DXGUID_LIB)) $(abspath $(DXERR_LIB)) winmm.lib $(abspath $(DSOUND_LIB)) $(abspath $(DINPUT8_LIB)) $(abspath $(BINK_LIB)) $(abspath $(XINPUT_LIB))

.DEFAULT_GOAL := build
.DELETE_ON_ERROR:
.PHONY: dependencies all build objects link Matching Debug run setup editor check check-source check-core check-scans lint fmt fmt-check format check-objects check-warnings lower-warning-budget test match diff inspect clean

all: build
build: link prune-objects
objects: $(OBJECTS) $(DIAGNOSTIC_OBJECTS)
link: $(EXE)
Matching:
	$(MAKE) BUILD_KIND=Matching build
Debug:
	$(MAKE) BUILD_KIND=Debug build
.PHONY: link-strict prune-objects proof stats
# Objects of renamed or removed units go, so nobody deletes objects by hand.
prune-objects:
	@$(PYTHON) tools/prune_objects.py $(OBJ_DIR) $(OBJECTS) $(DIAGNOSTIC_OBJECTS)
run: $(EXE)
	cd res && WINEPREFIX="$(CURDIR)/build/tools/wine" WINEDEBUG=-all WINEDLLOVERRIDES="winemenubuilder.exe=d" wine ../$(EXE)

# Directory dependencies also relink when a source is removed from the input list.
$(EXE): $(DEBUG_CAPTURE_HELPER) $(OBJECTS) $(DIAGNOSTIC_OBJECTS) $(RESOURCES) $(MODULE_LIBS) $(D3DX_LIB) $(DSOUND_LIB) $(D3D9_LIB) $(DINPUT8_LIB) $(XINPUT_LIB) $(BINK_LIB) $(DXERR_LIB) $(DXGUID_LIB) $(SOURCE_DIRS) src/resources/saga.manifest tools/resources.py config/ogg-vorbis.json tools/dependencies.py $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py tools/decomp.py tools/decomp-tools/mapped/linkorder.py config/units.csv
	$(PYTHON) tools/cc.py $(LINK_OPTIONS) --link --allow-unresolved $@ $$($(PYTHON) tools/decomp.py linkorder --program $(OBJECTS)) $(DIAGNOSTIC_OBJECTS) $(RESOURCES) -- $(LDFLAGS) $(call map_flag,$@) $(call pdb_flag,$@) $(LDLIBS)
	$(if $(RESOURCES),$(PYTHON) tools/resources.py --finish $@ src/resources/saga.manifest)

# The complete link: every referenced function must be implemented.
link-strict: $(DEBUG_STRICT_CAPTURE_HELPER) $(OBJECTS) $(DIAGNOSTIC_OBJECTS) $(RESOURCES) $(MODULE_LIBS) $(D3DX_LIB) $(DSOUND_LIB) $(D3D9_LIB) $(DINPUT8_LIB) $(XINPUT_LIB) $(BINK_LIB) $(DXERR_LIB) $(DXGUID_LIB)
	$(PYTHON) tools/cc.py $(LINK_OPTIONS) --link $(STRICT_EXE) $$($(PYTHON) tools/decomp.py linkorder --program $(OBJECTS)) $(DIAGNOSTIC_OBJECTS) $(RESOURCES) -- $(LDFLAGS) $(call map_flag,$(STRICT_EXE)) $(call pdb_flag,$(STRICT_EXE)) $(LDLIBS)

# Debug support contains diagnostics only and never enters Matching objects.
# Recompile this small Debug-only object so its identity tracks source edits and commits.
.PHONY: debug-identity
build/Debug/log.obj: src/debug/log.c src/debug/diagnostics.h src/debug/support.h $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/debug_identity.py debug-identity
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)

RESOURCE_FLAGS = /i $(@D) /i build/tools/msvc8/include /i build/tools/msvc8/PlatformSDK/Include
build/resources/original/saga.res: $(ORIGINAL_EXE) src/resources/saga.rc tools/resources.py tools/cc.py $(TOOLCHAIN_PINS) Makefile
	$(PYTHON) tools/resources.py --extract $(ORIGINAL_EXE) $(@D)
	$(PYTHON) tools/cc.py --resources $@ src/resources/saga.rc $(RESOURCE_FLAGS)
build/resources/placeholder/saga.res: src/resources/saga.rc tools/resources.py tools/cc.py $(TOOLCHAIN_PINS) Makefile
	$(PYTHON) tools/resources.py --placeholder $(@D)
	$(PYTHON) tools/cc.py --resources $@ src/resources/saga.rc $(RESOURCE_FLAGS)

$(MODULE_LIBS): $(OBJECTS) tools/cc.py tools/decomp.py tools/decomp-tools/mapped/linkorder.py config/units.csv Makefile
	$(PYTHON) tools/cc.py --library $@ $$($(PYTHON) tools/decomp.py linkorder --library $(@F:.lib=) $(OBJECTS))

$(BINK_LIB): tools/imports/binkw32.def tools/cc.py Makefile
	$(PYTHON) tools/cc.py --implib --decorated-exports $@ $<

# Each object depends on the headers it read (its .d file, written by cl /showIncludes through tools/cc.py),
# and on a stamp per base name of every file it read (SDK headers too): an added or removed project file of
# that name may be what an #include finds now (tools/cc.py update_name_stamps). An object without a .d file
# (built before them) depends on every project header.
NAME_STAMPS := $(OBJ_DIR)/.names
$(shell $(PYTHON) tools/cc.py --name-stamps $(NAME_STAMPS))
DEPFILES := $(wildcard $(OBJECTS:.obj=.d))
-include $(DEPFILES)
$(filter-out $(DEPFILES:.d=.obj),$(OBJECTS)): $(PROJECT_HEADERS)

# The original compiled these shader units with a precompiled header: its functions stand in the middle of each
# unit's code, behind the functions that wait for nothing (docs/codebase/units.md, "Function order in a unit").
SHADER_PCH_UNITS := HLSLShaderBuilder ShaderManagerHLSL nushadermanager_gen shader_compiler shader_dictionary shader_parser
$(SHADER_PCH_UNITS:%=$(OBJ_DIR)/nu2api/%.obj): CXXFLAGS += /Ycnu2api/nu3d/shaderpch.h /Fp$(@:.obj=.pch)

$(OBJ_DIR)/%.obj: src/%.cpp $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py --depfile $(@:.obj=.d) --name-stamps $(NAME_STAMPS) $< $@ $(CPPFLAGS) $(CXXFLAGS)

$(OBJ_DIR)/%.obj: src/%.c $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py --depfile $(@:.obj=.d) --name-stamps $(NAME_STAMPS) $< $@ $(CPPFLAGS) $(CXXFLAGS)

dependencies:
	$(PYTHON) tools/dependencies.py

$(DEPENDENCY_FILES): | dependencies
	@test -f $@

$(OBJ_DIR)/vendored/%.obj: src/lib/ogg-vorbis/%.c $(DEPENDENCY_FILES) config/ogg-vorbis.json tools/dependencies.py $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py --depfile $(@:.obj=.d) --name-stamps $(NAME_STAMPS) $(if $(TOOLCHAIN),--toolchain $(TOOLCHAIN) )$< $@ $(CPPFLAGS) $(CXXFLAGS)

setup: dependencies
	git submodule update --init
	$(PYTHON) tools/decomp-tools/vc8/setup.py build/tools msvc8 msvc8-rtm msvc8-runtime dxsdk wibo objdiff
	$(PYTHON) tools/check.py --editor

editor: dependencies
	$(PYTHON) tools/check.py --editor

# The checks of the source: everything but the build and the comparison.
check-source: lint check-core

lint: fmt-check dependencies
	$(PYTHON) tools/check.py --tidy

# Apply .clang-format to src/ (the vendored sources keep their own style); fmt-check only looks.
fmt format:
	$(PYTHON) tools/check.py --format-fix

fmt-check:
	$(PYTHON) tools/check.py --format

# The scans fail when a ceiling is exceeded (tools/decomp.py budget; warnings: check-warnings); report
# counters never fail. check-scans is check-core without the tool tests.
check-core: check-scans
	$(PYTHON) -m unittest discover -s tools/tests -p 'test_*.py'

check-scans: dependencies
	$(PYTHON) tools/check.py
	$(PYTHON) tools/decomp.py oddscan --check
	$(CLANG_PYTHON) tools/decomp.py declscan --check
	$(CLANG_PYTHON) tools/decomp.py castscan --check
	$(PYTHON) tools/decomp.py literalscan --check
	$(PYTHON) tools/decomp.py floatlit --check
	$(CLANG_PYTHON) tools/decomp.py layoutcheck
	$(CLANG_PYTHON) tools/decomp.py standalone --check


check-objects: objects
	$(PYTHON) tools/check.py --objects

# The source against the hashes of the original's bytes (config/retail-hashes.csv), and matching.json and README.md against
# that; needs no original executable. BASE=OLD.csv also checks that no hash of an older file was altered.
check: dependencies
	$(if $(BASE),$(PYTHON) tools/decomp.py retail --base "$(BASE)")
	$(PYTHON) tools/manifest.py verify
	$(PYTHON) tools/decomp.py results --check

# Distinct MSVC warnings per code against config/warning-budget.json (tools/cc.py records them per object).
check-warnings: objects
	@$(PYTHON) tools/msvcwarn.py --check $(BUILD_KIND) $(OBJECTS) $(DIAGNOSTIC_OBJECTS)

lower-warning-budget: objects
	@$(PYTHON) tools/msvcwarn.py --write-budget $(BUILD_KIND) $(OBJECTS) $(DIAGNOSTIC_OBJECTS)

test:
	$(PYTHON) -m unittest discover -s tools/tests -p 'test_*.py'

# Build, object identity against the last proven build, match only when code or data changed, scans and
# tool tests; one verdict line (tools/proof.py).
# ALLOW_FRAGILE=1 accepts the loss of functions listed in config/fragile-functions.txt.
proof:
	$(PYTHON) tools/proof.py $(if $(filter 1,$(ALLOW_FRAGILE)),--allow-fragile)

# Every counter of the last check-scans and check-warnings: ceilings and report counters.
stats:
	@$(PYTHON) tools/decomp.py budget --stats

# Compares everything with the original and writes config/retail-hashes.csv, matching.json, README.md and docs/badges/;
# FUNC=NuRand, or an address, compares that function only. diff lists it in full, also when it is the same.
ifeq ($(FUNC),)
match: link check-objects
	$(PYTHON) tools/decomp.py retail
	$(PYTHON) tools/decomp.py results
else
match: dependencies
	$(PYTHON) tools/match.py $(FUNC)
endif

diff: dependencies
	@test -n "$(FUNC)" || { echo 'Usage: make diff FUNC=NuRand'; exit 2; }
	$(PYTHON) tools/match.py -v $(FUNC)

inspect:
	$(PYTHON) tools/check.py --inspect

clean:
	rm -rf build/obj build/match build/Debug/obj
	rm -f build/Debug/*.obj.warnings build/warnings.json build/Debug/warnings.json
	rm -f build/LEGOStarWarsSaga.exe build/LEGOStarWarsSaga.pdb build/LEGOStarWarsSaga.map build/LEGOStarWarsSaga_debug.exe build/LEGOStarWarsSaga_debug.pdb
	rm -f build/strict/LEGOStarWarsSaga.strict.exe build/strict/LEGOStarWarsSaga.strict.pdb build/strict/LEGOStarWarsSaga.strict.map build/Debug/LEGOStarWarsSaga.strict_debug.exe build/Debug/LEGOStarWarsSaga.strict_debug.pdb
	rm -f build/saga_debug_capture.exe build/saga_debug_capture.pdb build/Debug/saga_debug_capture.exe build/Debug/saga_debug_capture.pdb build/Debug/stream_capture.obj build/Debug/log_copier.obj
	rm -f build/Debug/log.obj build/Debug/sound_monitor.obj build/Debug/crash_diagnostics.obj build/Debug/skin_trace.obj build/Debug/skin_trace_windows.obj build/Debug/LEGOStarWarsSaga_debug.pdb build/Debug/LEGOStarWarsSaga_debug.map

build/Debug/skin_trace.obj: src/debug/skin_trace.cpp src/debug/skin_trace.h src/debug/diagnostics.h $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)

build/Debug/skin_trace_windows.obj: src/debug/skin_trace_windows.cpp src/debug/skin_trace.h $(PROJECT_HEADERS) $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)

build/Debug/crash_diagnostics.obj: src/debug/crash_diagnostics.cpp src/debug/diagnostics.h src/debug/support.h $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)

ifeq ($(BUILD_KIND),Debug)
# The copier is a separate process: its main never enters the game executable.
build/Debug/stream_capture.obj: src/debug/stream_capture.c src/debug/diagnostics.h src/debug/support.h $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)

build/Debug/log_copier.obj: src/debug/log_copier.c $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)

build/saga_debug_capture.exe: build/Debug/log_copier.obj $(TOOLCHAIN_PINS) Makefile tools/cc.py
	$(PYTHON) tools/cc.py --link $@ $< -- /nologo /machine:x86 /subsystem:console /incremental:no /manifest:no /opt:noref /opt:noicf /DEBUG /PDB:build/saga_debug_capture.pdb

# Strict Debug lives in a second directory and resolves the same adjacent leaf.
build/Debug/saga_debug_capture.exe: build/saga_debug_capture.exe
	cp $< $@
	test ! -f build/saga_debug_capture.pdb || cp build/saga_debug_capture.pdb build/Debug/saga_debug_capture.pdb
endif

build/Debug/sound_monitor.obj: src/debug/sound_monitor.c src/debug/diagnostics.h src/debug/support.h $(TOOLCHAIN_PINS) Makefile tools/cc.py tools/lib.py
	$(PYTHON) tools/cc.py $< $@ $(CPPFLAGS) $(CXXFLAGS)
