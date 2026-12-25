# --- PC ---
# make             builds the PC tools and the tests
# make play        starts a battle in the terminal
# make test        runs the tests
# make simulate    simulates 100,000 battles
# make debug       runs the tests with memory error detection
#
# --- 3DS ---
# make 3ds             builds build/pukey-3ds.3dsx
# make cia             builds build/pukey-3ds.cia, to install in the HOME Menu
#                      (the first time, downloads and builds makerom and bannertool)
# make assets          makes the placeholder assets
# make sd              prepares build/sd/, to copy to the root of the SD card
# make azahar          installs the port on Azahar's SD card and starts it
#                       (keeps the assets already there)
# make azahar-cia      installs the .cia in Azahar
# make azahar-assets   replaces the assets there with the placeholders
#
# --- With your copy of the game (personal use, do not distribute) ---
# make convert         converts its assets to build/game-assets/
# make azahar-game     installs them on Azahar's SD card
# make sd-game         prepares build/sd/ with them
# make movies          lists its videos and their length (MOVIES="T_FAM_ T_PLAYER_" keeps those whose name contains one)
# make movie-sheets    the same, plus 8 frames of each in build/movies/<video>.png, to see what they show
#                      (FULL=1: whole frames, not only the square around Fam, in <video>_full.png)
# make sounds          lists its sounds, their format and length (SOUNDS="BGM SE_" keeps those whose name or folder contains one)
# make sound-files     the same, plus each one in build/sounds/<sound>.wav, to listen to them
# make files           lists its files whose path contains one of FILES (FILES="PUKE BGM"), and its archives
# If the game is elsewhere: make convert GAME=/path/to/the/game, or once and for all in local.mk (ignored by git):
#   GAME := /path/to/the/game
# With your own background image: make -B convert BACKGROUND=/path/screenshot.png
#
# --- Site for players (site/README.md) ---
# make site            makes build/site/, to host as is (only makes the assets folder)
# make serve-site      opens it on http://localhost:8000
#
# make clean           deletes build/

-include local.mk

CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra
DATA     := data/placeholder.txt
PROGRESS := data/placeholder-progress.txt
BUILD    := build

CORE     := $(wildcard src/core/*.cpp)
CORE_OBJ := $(CORE:%.cpp=$(BUILD)/%.o)
TOOLS    := $(patsubst tools/%.cpp,$(BUILD)/%,$(wildcard tools/*.cpp))

.PHONY: convert azahar-game sd-game movies movie-sheets sounds sound-files files
.PHONY: all play test simulate debug 3ds assets sd azahar azahar-assets clean
.SECONDARY:

all: $(TOOLS) $(BUILD)/tests/tests

$(TOOLS): $(BUILD)/%: $(BUILD)/tools/%.o $(CORE_OBJ)
	$(CXX) $^ -pthread -o $@

$(BUILD)/tests/tests: $(BUILD)/tests/tests.o $(CORE_OBJ)
	$(CXX) $^ -pthread -o $@

# -MMD -MP: also rebuilds when an .hpp changes
$(BUILD)/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

play: $(BUILD)/terminal
	./$< $(DATA)

test: $(BUILD)/tests/tests
	./$< $(DATA) $(PROGRESS)

simulate: $(BUILD)/terminal
	./$< $(DATA) --auto 100000

debug:
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -g -fsanitize=address,undefined $(CORE) tests/tests.cpp -o $(BUILD)/tests-debug
	./$(BUILD)/tests-debug $(DATA) $(PROGRESS)

# ---------------------------------------------------------------- 3DS

DEVKITPRO ?= /opt/devkitpro
ARM       := $(DEVKITPRO)/devkitARM/bin/arm-none-eabi-
DKTOOLS   := $(DEVKITPRO)/tools/bin
CTRU      := $(DEVKITPRO)/libctru
ARCH      := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CXXFLAGS3 := $(ARCH) -std=gnu++17 -O2 -Wall -Wextra -mword-relocations -ffunction-sections \
             -fno-rtti -fno-exceptions -D__3DS__ -isystem $(CTRU)/include
ifdef AUTOTEST
# AUTOTEST_LANGUAGE=English, French or Spanish: ignores the console's language
CXXFLAGS3 += -DAUTOTEST $(if $(AUTOTEST_LANGUAGE),-DAUTOTEST_LANGUAGE=$(AUTOTEST_LANGUAGE))
BUILD3    := $(BUILD)/arm-autotest$(AUTOTEST_LANGUAGE)
APP       := $(BUILD)/autotest$(AUTOTEST_LANGUAGE).3dsx
else
BUILD3    := $(BUILD)/arm
APP       := $(BUILD)/pukey-3ds.3dsx
endif
OBJ3      := $(patsubst %.cpp,$(BUILD3)/%.o,$(CORE) $(wildcard src/*.cpp src/platform/*.cpp src/ui/*.cpp))
SD        := $(BUILD)/sd/3ds/pukey-3ds
AZAHAR_SD := $(HOME)/.local/share/azahar-emu/sdmc
AZAHAR    := $(AZAHAR_SD)/3ds/pukey-3ds

3ds: $(APP)

$(BUILD3)/%.o: %.cpp Makefile
	@mkdir -p $(@D)
	$(ARM)g++ $(CXXFLAGS3) -MMD -MP -c $< -o $@

# Shader: assembled then included in the executable (it is code, not a game asset).
$(BUILD3)/color_shader.h: src/shaders/color.v.pica
	@mkdir -p $(@D)
	$(DKTOOLS)/picasso -o $(BUILD3)/color.shbin $<
	cd $(BUILD3) && xxd -i color.shbin | sed 's/^unsigned char/alignas(4) static const unsigned char/; s/^unsigned int/static const unsigned int/' > color_shader.h

$(BUILD3)/src/platform/shader.o: $(BUILD3)/color_shader.h
$(BUILD3)/src/platform/shader.o: CXXFLAGS3 += -I$(BUILD3)

$(APP:.3dsx=.elf): $(OBJ3)
	$(ARM)g++ -specs=3dsx.specs $(ARCH) -Wl,--gc-sections $^ -L$(CTRU)/lib -lcitro2d -lcitro3d -lctru -lm -o $@

# Icon: icon-game.png shows a glass from the game, the only exception to the "no assets" rule (docs/DESIGN.md, section 4).
# To remove it, replace this line with: ICON ?= icon/icon.png
ICON ?= icon/icon-game.png

# Description shown by the Homebrew Launcher, in French (2) and Spanish (5): smdhtool only knows one text.
# Each one must be at least as long as the English one, which it overwrites.
describe = printf '$(2)' | iconv -t UTF-16LE | \
	dd of=$(@:.3dsx=.smdh) bs=1 seek=$$((8 + $(1) * 512 + 128)) conv=notrunc status=none

.PHONY: FORCE
$(BUILD)/icon.choice: FORCE
	@mkdir -p $(@D)
	@echo '$(ICON)' | cmp -s - $@ || echo '$(ICON)' > $@

$(APP): $(APP:.3dsx=.elf) $(ICON) $(BUILD)/icon.choice
	$(DKTOOLS)/smdhtool --create "Pukey 3DS" "Unofficial port" "Adrien Besnier" \
		$(ICON) $(@:.3dsx=.smdh)
	$(call describe,2,Portage non officiel)
	$(call describe,5,Port no oficial)
	printf '\105' | dd of=$(@:.3dsx=.smdh) bs=1 seek=$$((0x2028)) conv=notrunc status=none # + "allows 3D"
	$(DKTOOLS)/3dsxtool $< $@ --smdh=$(@:.3dsx=.smdh)

# ---------------------------------------------------------------- CIA
# devkitPro has neither makerom nor bannertool: they are built from source, at a fixed version.
# makerom stays at 0.18.4: 0.19.0 loses the middle number of the version.
# To use installed ones: make cia MAKEROM=makerom BANNERTOOL=bannertool

# Raised by release-please (README.md, section Releases).
VERSION    := $(shell cat version.txt)
CIA        := $(APP:.3dsx=.cia)
CIA_TOOLS  := $(BUILD)/cia-tools
MAKEROM    ?= $(CIA_TOOLS)/Project_CTR/makerom/bin/makerom
BANNERTOOL ?= $(CIA_TOOLS)/bannertool/build/bannertool
# Number $(1) of the version, without its pre-release part (0.5.0-beta.1: 0, 5, 0), for the .cia
version     = $(word $(1),$(subst ., ,$(firstword $(subst -, ,$(VERSION)))))

# $(call fetch,folder,address,commit)
fetch = rm -rf $(1) && git init -q $(1) && git -C $(1) fetch -q --depth 1 $(2) $(3) && \
	git -C $(1) -c advice.detachedHead=false checkout -q FETCH_HEAD

.PHONY: cia azahar-cia
cia: $(CIA)

$(CIA_TOOLS)/Project_CTR/makerom/bin/makerom:
	$(call fetch,$(CIA_TOOLS)/Project_CTR,https://github.com/3DSGuy/Project_CTR,c0488dcb6c3048e6a519716f2b21e2c65859ca75)
	$(MAKE) -C $(CIA_TOOLS)/Project_CTR/makerom deps
	$(MAKE) -C $(CIA_TOOLS)/Project_CTR/makerom program

$(CIA_TOOLS)/bannertool/build/bannertool:
	$(call fetch,$(CIA_TOOLS)/bannertool,https://github.com/carstene1ns/3ds-bannertool,da573b13418acd0ac1803b43b30e8a155e5f83e2)
	cmake -S $(CIA_TOOLS)/bannertool -B $(@D) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(@D)

cia/banner.png: cia/banner.svg
	rsvg-convert -w 256 -h 128 $< -o $@

$(BUILD)/banner.bnr: cia/banner.png cia/banner.wav $(filter $(BUILD)/%,$(BANNERTOOL))
	$(BANNERTOOL) makebanner -i cia/banner.png -a cia/banner.wav -o $@

# $(APP) also makes the .smdh.
$(CIA): $(APP) $(BUILD)/banner.bnr cia/pukey-3ds.rsf $(filter $(BUILD)/%,$(MAKEROM))
	$(MAKEROM) -f cia -target t -exefslogo -rsf cia/pukey-3ds.rsf -elf $(APP:.3dsx=.elf) \
		-icon $(APP:.3dsx=.smdh) -banner $(BUILD)/banner.bnr \
		-ver $$(($(call version,1) * 1024 + $(call version,2) * 16 + $(call version,3))) -o $@

azahar-cia: $(CIA)
	azahar -i $(CIA)

assets: $(BUILD)/assets/manifest.txt

$(BUILD)/assets/manifest.txt: $(BUILD)/placeholder $(BUILD)/manifest $(DATA) $(PROGRESS)
	rm -rf $(BUILD)/assets $(BUILD)/images
	mkdir -p $(BUILD)/assets/gfx $(BUILD)/assets/data $(BUILD)/images
	./$(BUILD)/placeholder $(DATA) $(BUILD)/images
	set -e; for i in $(BUILD)/images/*.tga; do \
		$(DKTOOLS)/tex3ds -f auto-etc1 -z auto -o $(BUILD)/assets/gfx/$$(basename $$i .tga).t3x $$i; done
	cp $(DATA) $(BUILD)/assets/data/battle.txt
	cp $(PROGRESS) $(BUILD)/assets/data/progress.txt
	./$(BUILD)/manifest $(BUILD)/assets

sd: $(APP) assets
	rm -rf $(BUILD)/sd
	mkdir -p $(SD)
	cp $(APP) $(SD)/pukey-3ds.3dsx
	cp -r $(BUILD)/assets $(SD)/assets

azahar: $(APP) assets
	mkdir -p $(AZAHAR)
	cp $(APP) $(AZAHAR)/pukey-3ds.3dsx
	[ -e $(AZAHAR)/assets ] || cp -r $(BUILD)/assets $(AZAHAR)/assets
	azahar $(AZAHAR)/pukey-3ds.3dsx

azahar-assets: assets
	mkdir -p $(AZAHAR)
	rm -rf $(AZAHAR)/assets
	cp -r $(BUILD)/assets $(AZAHAR)/assets

# ---------------------------------------------------------------- copy of the game

GAME   ?= $(HOME)/.local/share/Steam/steamapps/common/PUKEY_GODDESS_SHOT_TRICK
DECODE := $(BUILD)/decode/release/decode

$(DECODE): converter/decode/Cargo.toml converter/decode/src/main.rs
	cd converter/decode && CARGO_TARGET_DIR=$(CURDIR)/$(BUILD)/decode cargo +nightly build --release

convert: $(BUILD)/game-assets/manifest.txt

$(BUILD)/game-assets/manifest.txt: $(DECODE) $(BUILD)/manifest $(BUILD)/decor $(BUILD)/room $(wildcard converter/*.py)
	rm -rf $(BUILD)/game-assets
	python3 converter/convert.py "$(GAME)" $(BUILD)/game-assets $(DECODE) $(DKTOOLS)/tex3ds $(if $(BACKGROUND),"$(BACKGROUND)")
	./$(BUILD)/manifest $(BUILD)/game-assets

azahar-game: convert
	mkdir -p $(AZAHAR)
	rm -rf $(AZAHAR)/assets
	cp -r $(BUILD)/game-assets $(AZAHAR)/assets

sd-game: $(APP) convert
	rm -rf $(BUILD)/sd
	mkdir -p $(SD)
	cp $(APP) $(SD)/pukey-3ds.3dsx
	cp -r $(BUILD)/game-assets $(SD)/assets

movies:
	python3 converter/movies.py "$(GAME)" $(MOVIES)

movie-sheets:
	python3 converter/movies.py --sheets $(BUILD)/movies $(if $(FULL),--full) "$(GAME)" $(MOVIES)

sounds: $(DECODE)
	python3 converter/sounds.py "$(GAME)" $(DECODE) $(SOUNDS)

sound-files: $(DECODE)
	python3 converter/sounds.py --wav $(BUILD)/sounds "$(GAME)" $(DECODE) $(SOUNDS)

files:
	python3 converter/files.py "$(GAME)" $(FILES)

# ---------------------------------------------------------------- site

SITE     := $(BUILD)/site
SITE_OBJ := $(BUILD)/site-obj
WEB      := $(SITE_OBJ)/tex3ds.js $(SITE_OBJ)/decor.js $(SITE_OBJ)/room.js $(SITE_OBJ)/manifest.js
EMCC     := docker run --rm -u $(shell id -u):$(shell id -g) -v "$(CURDIR)":/src -w /src -e EM_CACHE=/tmp/cache \
            emscripten/emsdk:4.0.10 emcc
EMFLAGS  := -std=c++17 -O3 -fexceptions -sMODULARIZE -sEXPORT_ES6 -sWASM_ASYNC_COMPILATION=0 -sENVIRONMENT=worker \
            -sALLOW_MEMORY_GROWTH -sMAXIMUM_MEMORY=4GB -sFORCE_FILESYSTEM -sINVOKE_RUN=0 -sEXPORTED_RUNTIME_METHODS=FS,callMain

.PHONY: site serve-site

$(SITE_OBJ)/decor.js: tools/decor.cpp tools/scene.hpp
$(SITE_OBJ)/room.js: tools/room.cpp tools/scene.hpp
$(SITE_OBJ)/manifest.js: tools/manifest.cpp src/core/manifest.cpp src/core/manifest.hpp
$(SITE_OBJ)/tex3ds.js: $(wildcard site/native/tex3ds/*)
$(SITE_OBJ)/tex3ds.js: EMFLAGS += -DNDEBUG -include cstdint -Isite/native/tex3ds

$(WEB): Makefile
	@mkdir -p $(@D)
	$(EMCC) $(EMFLAGS) $(filter %.cpp,$^) -o $@

$(SITE_OBJ)/decode.wasm: site/native/decode/Cargo.toml site/native/decode/src/lib.rs converter/decode/src/main.rs
	cd site/native/decode && CARGO_TARGET_DIR="$(CURDIR)/$(SITE_OBJ)/decode" \
		cargo +nightly build --release --target wasm32-unknown-unknown
	cp $(SITE_OBJ)/decode/wasm32-unknown-unknown/release/decode_web.wasm $@

$(SITE_OBJ)/node_modules/.package-lock.json: site/package.json site/package-lock.json
	@mkdir -p $(SITE_OBJ)
	cp $^ $(SITE_OBJ)/
	cd $(SITE_OBJ) && npm ci --ignore-scripts --no-bin-links

site: $(WEB) $(SITE_OBJ)/decode.wasm $(SITE_OBJ)/node_modules/.package-lock.json
	rm -rf $(SITE)
	mkdir -p $(SITE)/lib $(SITE)/tools $(SITE)/python $(SITE)/sources
	cp site/index.html site/style.css site/app.js site/worker.js site/LICENSES.txt $(SITE)/
	cp site/bridge.py converter/*.py $(SITE)/python/
	cp $(WEB) $(WEB:.js=.wasm) $(SITE_OBJ)/decode.wasm $(SITE)/tools/
	cp $(addprefix $(SITE_OBJ)/node_modules/pyodide/,pyodide.mjs pyodide.asm.mjs pyodide.asm.wasm python_stdlib.zip pyodide-lock.json) \
		$(addprefix $(SITE_OBJ)/node_modules/@ffmpeg/core/dist/esm/,ffmpeg-core.js ffmpeg-core.wasm) $(SITE)/lib/
	tar czf $(SITE)/sources/tex3ds.tar.gz -C site/native tex3ds
	touch $(SITE)/.nojekyll

serve-site: site
	@echo "Open http://localhost:8000 (Ctrl+C to stop)"
	python3 -m http.server -d $(SITE) -b 127.0.0.1 8000

clean:
	rm -rf $(BUILD)

-include $(shell find $(BUILD) -name '*.d' 2>/dev/null)
