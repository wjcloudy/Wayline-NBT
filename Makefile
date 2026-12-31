# The community builder checks out the SDK next to this repository.
SDK := $(abspath $(or $(NBT_SDK_DIR),deps/sdk))
ASSET_PY ?= python3
CORE := $(SDK)/build/lib/libnbt-sdk-host.a
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -O2 -fno-rtti -fno-exceptions -Isrc -Ibuild -I$(SDK)/include
APP := build/wayline
.PHONY: all run test
all: $(APP)
$(CORE):
	$(MAKE) -s -C $(SDK) $@
MARKERS := assets/i3-markers.zip assets/i3s-markers.zip
build/atlas.h build/resources/wayline.bin build/m40.wlmap &: tools/assets.py tools/glass.py assets/type.wli assets/instruments.wli assets/example.js assets/base.png assets/road.png assets/i3-side.png assets/symbols.png assets/i3-front.png assets/i3-top.png $(MARKERS)
	mkdir -p build/resources
	$(ASSET_PY) tools/assets.py
STUDIO := build/resources/i3.wl3 build/resources/i3s.wl3 build/resources/cabin.wl3 build/resources/cabins.wl3 build/resources/i3-NOTICE.txt build/resources/english.wlvoice build/resources/Tabler-LICENSE.txt build/resources/Readings-NOTICE.txt \
          build/resources/Lato.txt build/resources/Runtime-NOTICE.txt build/resources/NBTFoundry-NOTICE.txt build/resources/MPL-2.0.txt \
          build/resources/Map-NOTICE.txt build/resources/Wayline-NOTICE.txt
PHONE_ASSETS := android-auto/app/src/main/assets
DIRECTORIES := $(addprefix build/resources/ccs-,uk.wlc us.wlc fr.wlc)
$(DIRECTORIES) &: tools/maps/charge_directory.py $(addprefix $(PHONE_ASSETS)/,ccs.jsonl us.jsonl fr.jsonl charger-editions.json irve-ports.json)
	$(ASSET_PY) -B tools/maps/charge_directory.py --output build/resources
$(STUDIO): build/resources/%: assets/%
	mkdir -p build/resources
	cp $< $@
$(APP): build/m40.wlmap src/*.cpp src/*.hpp src/ui/*.inc build/atlas.h build/resources/wayline.bin $(CORE) | $(STUDIO) $(DIRECTORIES)
	$(CXX) $(CXXFLAGS) src/*.cpp $(SDK)/ui/frame.cpp $(SDK)/ui/gl_presenter.cpp $(CORE) -lX11 -lEGL -lGLESv2 -lm -ldl -lpthread -o $@
build/playback: tests/playback.cpp $(APP) | $(STUDIO)
	$(CXX) $(CXXFLAGS) $< $(filter-out src/main.cpp,$(wildcard src/*.cpp)) $(SDK)/ui/frame.cpp $(SDK)/ui/gl_presenter.cpp $(CORE) -lX11 -lEGL -lGLESv2 -lm -ldl -lpthread -o $@
run: $(APP)
	./$(APP)
HOST_PY := LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1440x600x24" python3 -u
HOST_TESTS := $(addprefix build/,$(addsuffix -test,model telemetry chase maps postcodes i3 spoken))
build/i3-test: tests/i3.cpp src/i3.cpp src/*.hpp | $(STUDIO)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< src/i3.cpp -o $@
build/%-test: tests/%.cpp src/*.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@
.PHONY: test-core test-ui test-cadence test-pack test-link test-arm test-worker test-transfer test-offline test-roads test-uk-chargers
build/state-test build/offline-test: build/%-test: tests/%.cpp src/*.hpp src/*.cpp build/atlas.h $(CORE)
	$(CXX) $(CXXFLAGS) $< $(filter-out src/main.cpp,$(wildcard src/*.cpp)) $(SDK)/ui/frame.cpp $(SDK)/ui/gl_presenter.cpp $(CORE) -lX11 -lEGL -lGLESv2 -lm -ldl -lpthread -o $@
test-transfer: build/transfer-test
	./build/transfer-test
build/height-test: tests/height.cpp src/router.cpp src/*.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< src/router.cpp -o $@
.PHONY: test-height
test-height: build/height-test
	mkdir -p build/test-height
	./build/height-test build/test-height "$(PACK)"
build/probe: tests/route_probe.cpp src/router.cpp src/*.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< src/router.cpp -o $@
build/endpoint-probe: tests/endpoint_probe.cpp src/router.cpp src/*.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@
build/regional/regions: tests/regions.cpp src/router.cpp src/*.hpp
	mkdir -p build/regional
	$(CXX) $(CXXFLAGS) $< src/router.cpp -o $@
.PHONY: test-luxembourg
LUX ?= build/regional/LU
test-luxembourg: build/regional/regions
	mkdir -p build/regional/test-lu
	./build/regional/regions "$(LUX)/uk.wlg" build/regional/test-lu
test-uk-chargers: build/endpoint-probe
	python3 tests/uk_chargers.py
test-offline: build/offline-test
	mkdir -p build/road-check
	./build/offline-test
test-roads: $(APP) build/probe test-offline
	python3 tests/uk_roads.py
	$(HOST_PY) tests/offline_ui.py
test-core: build/height-test $(HOST_TESTS) build/state-test test-offline $(DIRECTORIES)
	mkdir -p build/test-files-profile build/test-postcodes build/test-settings
	mkdir -p build/test-height
	./build/height-test build/test-height
	python3 -B tests/glyphs.py
	python3 -B tests/regions.py
	python3 -B tests/charge_directory.py
	./build/state-test
	./build/model-test
	./build/telemetry-test $(REPLIES)
	./build/chase-test
	./build/maps-test assets/replay
	./build/maps-test --directories build/resources
	./build/postcodes-test
	./build/i3-test
	./build/spoken-test
test-cadence: $(APP)
	$(HOST_PY) tests/cadence.py
test-ui: $(APP)
	$(HOST_PY) tests/window.py
	$(HOST_PY) tests/lane_views.py
	$(HOST_PY) tests/studio.py
	$(HOST_PY) tests/cockpit.py
	$(HOST_PY) tests/drive_views.py
	$(HOST_PY) tests/topbar.py
	$(HOST_PY) tests/actions.py
	$(HOST_PY) tests/manager_options.py
	$(HOST_PY) tests/free_drive.py
	$(HOST_PY) tests/local_readings.py
	$(HOST_PY) tests/service.py
test: test-core test-ui

# Optional full data and Android integration suites. See docs/Testing.md.
PACK ?= build/pack
JAVA ?= java
test-pack: build/maps-test build/postcodes-test
	mkdir -p build/test-postcodes
	./build/maps-test "$(PACK)" uk
	./build/postcodes-test "$(PACK)"
test-link: $(APP) build/routes-test
	mkdir -p build/route-checks
	./build/routes-test
	$(HOST_PY) tests/controls.py
	$(HOST_PY) tests/guidance.py
test-arm: module
	python3 tests/arm_runner.py
	$(HOST_PY) tests/service.py --arm-service
test-worker:
	python3 tests/worker.py "$(JAVA)" "$(UK_ZIP)"

MGR := $(abspath deps/manager)
VER := 0.5.14
SEQ := 25
# Keep Settings > How to use in step with the packaged version.
$(APP) build/evo/main.o: CXXFLAGS += -DWAYLINE_VERSION='"$(VER)"'
$(APP) build/evo/main.o: Makefile
PACKAGE := release/wayline-$(VER).nbt
NBT_MOD_ROOT := $(SDK)
NBT_MOD_BUILD := $(SDK)/build
ifeq ($(strip $(NBT_SDK_DIR)),)
ifneq (,$(wildcard $(HOME)/.cache/wayline/nbt-toolchain-1.6.0/VERSION))
NBT_TOOLCHAIN ?= $(HOME)/.cache/wayline/nbt-toolchain-1.6.0
endif
endif
include $(SDK)/module/flags.mk
# Only the runtime, input and GL are needed, no emulators or LVGL.
NBT_MOD_SDK_LIBS := $(addprefix $(SDK)/build/lib/,libnbt-sdk-mod.a libnbt-module-gl.a)
NBT_MOD_APP_LIBS = --start-group $(NBT_MOD_SDK_LIBS) $(NBT_MOD_RT_LIBS) --end-group
ARMOBJ := $(patsubst src/%.cpp,build/evo/%.o,$(wildcard src/*.cpp)) build/evo/gl_presenter.o build/evo/frame.o
KEY ?= $(HOME)/.nbt/wayline-key.pem
.PHONY: arm-sdk module package verify
arm-sdk:
	$(MAKE) -s -C $(SDK) NBT_TOOLCHAIN=$(NBT_TOOLCHAIN) $(NBT_MOD_SDK_LIBS) $(SDK)/build/lib/libnbt-module-rt.a
build/evo/%.o: src/%.cpp src/*.hpp src/ui/*.inc build/atlas.h | arm-sdk
	mkdir -p build/evo
	$(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) $(CXXFLAGS) -DWAYLINE_HEADUNIT -c $< -o $@
build/evo/%.o: $(SDK)/ui/%.cpp | arm-sdk
	mkdir -p build/evo
	$(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) $(CXXFLAGS) -c $< -o $@
module: $(ARMOBJ) build/resources/wayline.bin $(STUDIO) $(DIRECTORIES)
	$(call nbt_module_link,build/wayline.so,$(ARMOBJ),LicenseRef-Wayline AND MPL-2.0)
package: module
	@set -eu; tmp=$$(mktemp -d build/signed.XXXXXX); \
	python3 $(MGR)/tools/package.py @release/package.args --key "$(KEY)" --assets build/resources --output "$$tmp/wayline.nbt" --version $(VER) --sequence $(SEQ) build/wayline.so; \
	$(MGR)/build/nbt-verify "$$tmp/wayline.nbt" release/wayline-public.pem wayline nbt_6.5_armv7 >/dev/null; \
	mv "$$tmp/wayline.nbt" "$(PACKAGE)"; rmdir "$$tmp"
	$(MAKE) verify
verify:
	$(MGR)/build/nbt-verify $(PACKAGE) release/wayline-public.pem wayline nbt_6.5_armv7
