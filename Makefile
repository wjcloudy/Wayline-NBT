SDK := $(abspath deps/sdk)
CORE := $(SDK)/build/lib/libnbt-sdk-host.a
CXXFLAGS := -std=c++11 -Wall -Wextra -Werror -O2 -fno-rtti -fno-exceptions -Isrc -Ibuild -I$(SDK)/include
APP := build/wayline
.PHONY: all run test
all: $(APP)
$(CORE):
	$(MAKE) -s -C $(SDK) $@
build/atlas.h build/resources/wayline.bin build/icon.png build/m40.wlmap &: tools/assets.py tools/glass.py assets/example.js assets/base.png assets/road.png assets/studio.png assets/symbols.png
	mkdir -p build/resources
	python3 tools/assets.py
$(APP): build/m40.wlmap src/*.cpp src/*.hpp build/atlas.h build/resources/wayline.bin build/icon.png $(CORE)
	$(CXX) $(CXXFLAGS) src/*.cpp $(SDK)/ui/frame.cpp $(SDK)/ui/gl_presenter.cpp $(CORE) -lX11 -lEGL -lGLESv2 -lm -ldl -lpthread -o $@
run: $(APP)
	./$(APP)
build/model-test: tests/model.cpp src/model.hpp src/live.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) $< -o $@
test: $(APP) build/model-test
	./build/model-test
	LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1440x600x24" python3 tests/window.py

MGR := $(abspath deps/manager)
VER := 0.4.0
SEQ := 4
PACKAGE := release/wayline-$(VER).nbt
NBT_MOD_ROOT := $(SDK)
NBT_MOD_BUILD := $(SDK)/build
NBT_TOOLCHAIN ?= $(HOME)/.cache/wayline/nbt-toolchain-1.6.0
include $(SDK)/module/flags.mk
# Only the runtime, input and GL are needed, no emulators or LVGL.
NBT_MOD_SDK_LIBS := $(addprefix $(SDK)/build/lib/,libnbt-sdk-mod.a libnbt-module-gl.a)
NBT_MOD_APP_LIBS = --start-group $(NBT_MOD_SDK_LIBS) $(NBT_MOD_RT_LIBS) --end-group
ARMOBJ := build/evo/main.o build/evo/gl_presenter.o build/evo/frame.o
KEY ?= $(HOME)/.nbt/wayline-key.pem
.PHONY: arm-sdk module package verify
arm-sdk:
	$(MAKE) -s -C $(SDK) NBT_TOOLCHAIN=$(NBT_TOOLCHAIN) $(NBT_MOD_SDK_LIBS) $(SDK)/build/lib/libnbt-module-rt.a
build/evo/%.o: src/%.cpp src/*.hpp build/atlas.h | arm-sdk
	mkdir -p build/evo
	$(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) $(CXXFLAGS) -DWAYLINE_HEADUNIT -c $< -o $@
build/evo/%.o: $(SDK)/ui/%.cpp | arm-sdk
	mkdir -p build/evo
	$(NBT_MOD_CXX) $(NBT_MOD_CXXFLAGS) $(CXXFLAGS) -c $< -o $@
module: $(ARMOBJ)
	$(call nbt_module_link,build/wayline.so,$(ARMOBJ),LicenseRef-Wayline AND MPL-2.0)
package: module
	@set -eu; tmp=$$(mktemp -d build/signed.XXXXXX); \
	python3 $(MGR)/tools/package.py @release/package.args --key "$(KEY)" --assets build/resources --output "$$tmp/wayline.nbt" --version $(VER) --sequence $(SEQ) build/wayline.so; \
	$(MGR)/build/nbt-verify "$$tmp/wayline.nbt" release/wayline-public.pem wayline nbt_6.5_armv7 >/dev/null; \
	mv "$$tmp/wayline.nbt" "$(PACKAGE)"; rmdir "$$tmp"
	$(MAKE) verify
verify:
	$(MGR)/build/nbt-verify $(PACKAGE) release/wayline-public.pem wayline nbt_6.5_armv7
