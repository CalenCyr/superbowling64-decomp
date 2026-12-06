# Versions (AGENTS.md, "Versions"): VERSION=us (the default: build/, asm/, assets/) or VERSION=jp (build/jp/, the
# splat output in ver/jp/asm/ and ver/jp/assets/, superbowling.jp.yaml and config/jp/). The C defines VERSION_US or
# VERSION_JP to 1, so the shared source spells a difference as `#if VERSION_JP` (include/include_asm.h then takes
# INCLUDE_ASM's asm/... paths from ver/jp/).
VERSION  ?= us
BASENAME := superbowling
ifeq ($(VERSION),us)
BUILD    := build
YAML     := $(BASENAME).yaml
LD_SCRIPT := $(BASENAME).ld
SHA1     := 56937a9e9536af55ebed06480413265848c4a04a
ASM_DIR  := asm
ASSET_DIR := assets
UNDEF_SYMS := undefined_syms.txt
AUTO_DIR :=
VERSION_DEFINE := -DVERSION_US=1 -DNDEBUG
else ifeq ($(VERSION),jp)
BUILD    := build/jp
YAML     := $(BASENAME).jp.yaml
LD_SCRIPT := $(BASENAME).jp.ld
SHA1     := faa5ffdffec1fa56125130becb6e150032c6923e
ASM_DIR  := ver/jp/asm
ASSET_DIR := ver/jp/assets
UNDEF_SYMS := config/jp/undefined_syms.txt
AUTO_DIR := ver/jp/
VERSION_DEFINE := -DVERSION_JP=1
else
$(error VERSION must be us or jp)
endif
ROM      := $(BUILD)/$(BASENAME).z64
ELF      := $(BUILD)/$(BASENAME).elf

CROSS    := mips64-linux-gnu-
AS       := $(CROSS)as
LD       := $(CROSS)ld -m elf32btsmip
OBJCOPY  := $(CROSS)objcopy
AR       := $(CROSS)ar

ASFLAGS  := -EB -march=vr4300 -mabi=32 -G0 -I include

# KMC GCC 2.7.2; its driver runs KMC as 2.6, which the matching code needs (e.g. `move` -> addu).
GCC_DIR  := tools/gcc_2.7.2
CC       := COMPILER_PATH=$(GCC_DIR) $(GCC_DIR)/gcc -B$(GCC_DIR)/
CFLAGS   := -c -G0 -mips3 -mgp32 -mfp32 -O2 -Wa,-N -nostdinc -I include -I src -I lib/ultralib/include $(VERSION_DEFINE)
# KMC's libkmc was built with -O, not the game's -O2: its code is unscheduled (rand stores its state before it
# computes the result; -O2's scheduler moves the store last).
$(BUILD)/src/libkmc/%.o: CFLAGS := $(subst -O2,-O,$(CFLAGS))

# libultra: decompals ultralib (git submodule), built as 2.0K (US) or 2.0I (JP) libgultra_rom with the same KMC compiler. splat `lib`
# subsegments place its members; the link pulls them from the archive by symbol, as the original link did.
# MDEBUG_FILES= assembles monutil.s (IDO-only, unused here) with KMC as instead of IDO.
ULTRALIB  := lib/ultralib
ultralib_a = $(BUILD)/ultralib/$(1)/libgultra_rom/libgultra_rom.a
ultralib_flags = TARGET=libgultra_rom VERSION=$(1) COMPARE=0 CROSS=$(CROSS) COMPILER_DIR=$(CURDIR)/$(GCC_DIR) \
	MDEBUG_FILES= BUILD_ROOT=../../$(BUILD)/ultralib
ifeq ($(VERSION),us)
LIBULTRA  := $(call ultralib_a,K)
$(LIBULTRA): FORCE
	$(MAKE) -s --no-print-directory -C $(ULTRALIB) $(call ultralib_flags,K) -j$(shell nproc)
else
# JP links 2.0I with Nintendo's patch members (2.0I_patch, which ultralib does not build): ultralib's 2.0J sources
# give the patched members, its 2.0I sources the members config/jp/libultra_2.0I.txt lists. The two archives are
# merged into one: 2.0J's, with those members replaced by 2.0I's.
LIBULTRA_I_MEMBERS := $(shell cat config/jp/libultra_2.0I.txt)
LIBULTRA  := $(BUILD)/ultralib/libgultra_rom.a
$(BUILD)/ultralib/%/libgultra_rom/libgultra_rom.a: FORCE
	$(MAKE) -s --no-print-directory -C $(ULTRALIB) $(call ultralib_flags,$*) -j$(shell nproc)
# Seven pfs and controller-pak members are an earlier patch than 2.0J's: lib/ultralib-jp/ holds ultralib's 2.0J sources
# of them edited back to it (each file's header says how). They are built as 2.0J with ultralib's flags and
# replace 2.0J's members.
ULTRALIB_JP_C := $(wildcard lib/ultralib-jp/src/io/*.c)
ULTRALIB_JP_O := $(ULTRALIB_JP_C:lib/ultralib-jp/%.c=$(BUILD)/ultralib/2.0I_patch/%.o)
$(BUILD)/ultralib/2.0I_patch/%.o: lib/ultralib-jp/%.c
	@mkdir -p $(@D)
	cd $(<D) && COMPILER_PATH=$(CURDIR)/$(GCC_DIR) $(CURDIR)/$(GCC_DIR)/gcc -B$(CURDIR)/$(GCC_DIR)/ -w -nostdinc -c -G 0 \
	  -mgp32 -mfp32 -D_LANGUAGE_C -funsigned-char -mips3 -D_MIPS_SZLONG=32 -D__USE_ISOC99 -DF3DEX_GBI \
	  -DBUILD_VERSION=VERSION_J -DBUILD_VERSION_STRING=\"2.0J\" -DNDEBUG -D_FINALROM -O3 $(<F) -I . \
	  -I $(CURDIR)/$(ULTRALIB)/src/io -I $(CURDIR)/$(ULTRALIB)/include -I $(CURDIR)/$(ULTRALIB)/include/compiler/gcc \
	  -I $(CURDIR)/$(ULTRALIB)/include/PR -o $(CURDIR)/$@
$(LIBULTRA): $(call ultralib_a,I) $(call ultralib_a,J) config/jp/libultra_2.0I.txt $(ULTRALIB_JP_O)
	rm -rf $(BUILD)/ultralib/2.0I && mkdir -p $(BUILD)/ultralib/2.0I
	cd $(BUILD)/ultralib/2.0I && $(AR) x $(CURDIR)/$(call ultralib_a,I) $(LIBULTRA_I_MEMBERS)
	cp $(call ultralib_a,J) $@.tmp
	$(AR) r $@.tmp $(addprefix $(BUILD)/ultralib/2.0I/,$(LIBULTRA_I_MEMBERS)) $(ULTRALIB_JP_O)
	mv $@.tmp $@
endif

S_FILES   := $(shell find $(ASM_DIR) -name '*.s' -not -path '$(ASM_DIR)/nonmatchings/*' 2>/dev/null)
# JP compiles only the units its splat config links as C (the rest of src/ is US-only C, asm in JP)
ifeq ($(VERSION),us)
C_FILES   := $(shell find src -name '*.c' 2>/dev/null)
else
C_FILES   := $(sort $(patsubst $(BUILD)/%.o,%.c,$(shell grep -o '$(BUILD)/src/[A-Za-z0-9_/]*\.o' $(LD_SCRIPT) 2>/dev/null)))
endif
BIN_FILES := $(shell find $(ASSET_DIR) -name '*.bin' 2>/dev/null)
O_FILES   := $(S_FILES:%.s=$(BUILD)/%.o) $(C_FILES:%.c=$(BUILD)/%.o) $(BIN_FILES:%.bin=$(BUILD)/%.o)

.PHONY: jp-gen-check filemap-check all split gate clean expected report diff rules rules-test rename-test shift-test assets-check assets-test mod mod-test n64crc-test equiv equiv-test sigdb sigscan-test sigscan-check FORCE

OBJDIFF  := tools/objdiff/objdiff-cli

all: $(ROM)

split:
	python3 -m splat split $(YAML)

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) -o $@ $<

# A unit whose original file name is known (config/source_names.txt) is compiled under that name, as the original
# was (`gcc ... mem.c` in its own folder): JP's assert() passes __FILE__, and the bytes hold the name. The compiler
# runs in $(BUILD)/srcname/<unit>/ on a link of that name to the source, with the include paths made absolute.
SRCNAMES := $(shell sed -n 's/^\([0-9A-Za-z_/]\{1,\}\)[[:space:]]\{1,\}\([0-9A-Za-z_.]\{1,\}\.c\)\([[:space:]].*\)\{0,1\}$$/\1:\2/p' config/source_names.txt)
comma    := ,
srcname = $(patsubst $(1):%,%,$(filter $(1):%,$(SRCNAMES)))
CC_ABS   := COMPILER_PATH=$(CURDIR)/$(GCC_DIR) $(CURDIR)/$(GCC_DIR)/gcc -B$(CURDIR)/$(GCC_DIR)/

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(if $(call srcname,$(patsubst src/%,%,$*)),\
	mkdir -p $(BUILD)/srcname/$* && ln -sfn $(CURDIR)/$< $(BUILD)/srcname/$*/$(call srcname,$(patsubst src/%,%,$*)) && \
	cd $(BUILD)/srcname/$* && $(CC_ABS) $(subst -I ,-I $(CURDIR)/,$(CFLAGS)) -Wa$(comma)-I$(CURDIR) -o $(CURDIR)/$@ \
	$(call srcname,$(patsubst src/%,%,$*)),\
	$(CC) $(CFLAGS) -o $@ $<)

$(BUILD)/%.o: %.bin
	@mkdir -p $(dir $@)
	$(LD) -r -b binary -o $@ $<

# splat's undefined_*_auto.txt pin every symbol the asm references outside an asm-defined label to its retail
# address, including symbols the C defines; a plain assignment would override the C definition, so the link takes
# them as PROVIDE: an address applies only to a symbol no object defines (the C definition moves when code shifts).
$(BUILD)/%_auto.ld: %_auto.txt
	@mkdir -p $(dir $@)
	sed -E 's/^([A-Za-z0-9_.$$]+) = (0x[0-9A-Fa-f]+);/PROVIDE(\1 = \2);/' $< > $@

AUTO_SYMS := $(BUILD)/$(AUTO_DIR)undefined_syms_auto.ld $(BUILD)/$(AUTO_DIR)undefined_funcs_auto.ld

$(ELF): $(O_FILES) $(LIBULTRA) $(LD_SCRIPT) $(UNDEF_SYMS) $(AUTO_SYMS)
	$(LD) -T $(LD_SCRIPT) -T $(UNDEF_SYMS) $(AUTO_SYMS:%=-T %) \
		--no-check-sections -Map $(BUILD)/$(BASENAME).map -o $@ $(LIBULTRA)

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@

# The byte gate: clean rebuild into a fresh build/, judged by exit codes and the hash.
gate:
	rm -rf $(BUILD)
	$(MAKE) --no-print-directory all
	@echo "$(SHA1)  $(ROM)" | sha1sum -c --quiet - && echo "GATE OK: $(ROM) matches retail SHA-1 $(SHA1)"

clean:
	rm -rf $(BUILD)

# Snapshot a green build as objdiff's target objects.
expected: gate
	rm -rf expected && mkdir -p expected && cp -r $(BUILD) expected/$(BUILD)

objdiff.json: $(C_FILES) $(LIBULTRA) superbowling.yaml tools/objdiff_config.py config/rules.txt
	python3 tools/objdiff_config.py

ifeq ($(VERSION),us)
report: all objdiff.json
	$(OBJDIFF) report generate -o report.json
	-python3 tools/rules.py --no-advisory --report report.json --json $(BUILD)/rules.json > /dev/null
	python3 tools/progress.py report.json --rules $(BUILD)/rules.json
else
# another version: which source each linked function is built from (objdiff measures US)
report: all
	python3 tools/version_report.py --build $(BUILD) --cross $(CROSS)
endif

# Shiftability: relink the built objects with SHIFT bytes inserted after AFTER (default: main's first C unit's
# .text) into build/shift/, and check that every reference moved with its target (tools/shift_test.py). Opt-in; the
# normal build and the gate are untouched. make shift-test [SHIFT=0x40] [AFTER='build/src/1060.o(.text)']
SHIFT ?= 0x40
AFTER ?= build/src/1060.o(.text)
shift-test: all
	python3 tools/shift_test.py --shift $(SHIFT) --after '$(AFTER)'

# Modified ROM: link the same objects without the retail pad (assets/pad.bin, 0xFF to 8 MB) into build/mod/, fill
# with 0xFF to 8 MB (the next power of two if larger) and recompute the CIC-6102 header checksum
# (tools/n64crc.py). Opt-in; the normal build and the gate are untouched. Unmodified, it equals the retail ROM.
# make mod ASSETS=packed takes the asset segments from assets_ext/packed/ (tools/assets.py pack) instead of assets/:
# the ROM layout follows their sizes (tools/mod_ld.py); `make mod-test` checks an extract/pack/mod round trip.
ASSETS ?=
PACKED ?= assets_ext/packed
MOD     ?= $(BUILD)/mod
MOD_ROM := $(MOD)/$(BASENAME).z64
mod: $(O_FILES) $(LIBULTRA) $(LD_SCRIPT) $(AUTO_SYMS)
	@mkdir -p $(MOD)
	python3 tools/mod_ld.py $(LD_SCRIPT) $(MOD)/$(BASENAME).ld --ld "$(LD)" $(if $(filter packed,$(ASSETS)),--packed $(PACKED) --objdir $(MOD)/assets)
	$(LD) -T $(MOD)/$(BASENAME).ld -T undefined_syms.txt $(AUTO_SYMS:%=-T %) \
		--no-check-sections -Map $(MOD)/$(BASENAME).map -o $(MOD)/$(BASENAME).elf $(LIBULTRA)
	$(OBJCOPY) -O binary $(MOD)/$(BASENAME).elf $(MOD_ROM)
	python3 tools/n64crc.py --fix --pad 0x800000 $(MOD_ROM)

# The opt-in round trip (needs rom.z64; skips without it): extract, pack, make mod ASSETS=packed, edit, repeat.
mod-test: all
	python3 tools/mod_test.py

n64crc-test:
	python3 tools/n64crc_tests/run.py

# Differential test of the parked NON_MATCHING drafts against retail (tools/equiv.py; opt-in, needs rom.z64, skips
# without it). Its packages go in the ignored .equiv-venv/, made on first use. make equiv [FUNCS='A B'] [CASES=2000]
EQUIV_VENV := .equiv-venv
CASES ?= 2000
FUNCS ?=
$(EQUIV_VENV)/.ok:
	python3 -m venv $(EQUIV_VENV)
	$(EQUIV_VENV)/bin/pip -q install unicorn==2.1.4 pyelftools numpy && touch $@

equiv:
	@if [ ! -f rom.z64 ]; then echo "equiv: rom.z64 missing; skipped"; exit 0; fi; \
	$(MAKE) --no-print-directory $(EQUIV_VENV)/.ok || { echo "equiv: no $(EQUIV_VENV) (pip failed); skipped"; exit 0; }; \
	$(MAKE) --no-print-directory all && $(EQUIV_VENV)/bin/python tools/equiv.py --cases $(CASES) $(FUNCS)

equiv-test: $(EQUIV_VENV)/.ok
	$(EQUIV_VENV)/bin/python tools/equiv_tests/run.py

# Rule checker: make rules [UNIT=src/<unit>] (all src/**/*.c by default); exits non-zero on [match] findings.
rules:
	python3 tools/rules.py $(UNIT)

rules-test:
	python3 tools/rules_tests/run.py

# Struct member rename, driven by the compiler's errors: python3 tools/rename_member.py TYPE OLD NEW [--note ...]
rename-test:
	python3 tools/rename_member_tests/run.py

# Library signatures (docs/library-reuse.md): `make sigdb` rebuilds config/signatures/ from the build; `sigscan-test`
# needs no ROM; `sigscan-check` scans rom.z64 and holds every linked library function to its address in the build.
sigdb: all
	python3 tools/sigscan/build_db.py

sigscan-test:
	python3 tools/sigscan_tests/run.py

sigscan-check: all
	python3 tools/sigscan/check.py

# JP's config, regenerated from both ROMs and the US build (opt-in; needs baserom.jp.z64): must equal the committed
# config/jp/symbol_addrs.txt and superbowling.jp.yaml. filemap-check: include/files.h's US/JP file index pairs.
jp-gen-check:
	$(MAKE) --no-print-directory all
	$(MAKE) --no-print-directory VERSION=jp build/jp/ultralib/I/libgultra_rom/libgultra_rom.a build/jp/ultralib/J/libgultra_rom/libgultra_rom.a
	sh tools/jp/generate.sh && echo "JPGEN OK: the JP config regenerates unchanged"

filemap-check:
	python3 tools/filemap.py --check include/files.h

# Assets (opt-in, not part of `make` or `make gate`): extract the ROM's files to assets_ext/, pack them back, compare
assets-check:
	python3 tools/assets.py extract rom.z64 -d assets_ext
	python3 tools/assets.py check rom.z64 -d assets_ext

assets-test:
	python3 tools/assets_tests/run.py

# make diff UNIT=src/166B0 FUNC=Snd_SetFxType  (text diff; `$(OBJDIFF) diff -u <unit> <func>` for the TUI)
diff: all
	python3 tools/fdiff.py $(BUILD)/$(UNIT).o $(FUNC)

# Per-unit optimisation: these units inline their own earlier functions at their call sites (-O3 in gcc 2.7.2).
$(BUILD)/src/2DF0.o $(BUILD)/src/3AD0.o $(BUILD)/src/4890.o $(BUILD)/src/4DC0.o $(BUILD)/src/53B0.o $(BUILD)/src/5C10.o $(BUILD)/src/gscode/58F40.o $(BUILD)/src/gscode/5EC00.o $(BUILD)/src/opcode/6CC50.o: CFLAGS += -O3
