_USE_GLFW-Android :=
_USE_GLFW-iOS     :=
_USE_GLFW-${cross} ?= 1
MK_USE_GLFW := ${_USE_GLFW-${cross}}
BE := glfw
INPUT-fb := dev
INPUT-glfw := glfw

LDLIBS := -lm -lxxhash -lcorm -lstele -lpng ${LDLIBS-${BE}}
LDLIBS-Linux += -lEGL -Wl,--no-as-needed -lstele -Wl,--as-needed
LDLIBS-Windows += -lshell32

obj-common := img png jpeg tile cam particle webgl_native \
	input input-mobile
obj-glfw := glfw input-glfw
liblamina-obj-y := ${obj-common:%=src/%.o}
liblamina-obj-y-Linux     := ${obj-glfw:%=src/%.o} src/fb.o src/input-dev.o
liblamina-obj-y-OpenBSD   := ${obj-glfw:%=src/%.o}
liblamina-obj-y-FreeBSD   := ${obj-glfw:%=src/%.o}
liblamina-obj-y-NetBSD    := ${obj-glfw:%=src/%.o}
liblamina-obj-y-DragonFly := ${obj-glfw:%=src/%.o}
liblamina-obj-y-Darwin    := ${obj-glfw:%=src/%.o}
liblamina-obj-y-Windows   := ${obj-glfw:%=src/%.o}
liblamina-obj-y-Android   := src/android_egl.o
liblamina-obj-y-iOS       := src/ios_gl.o

CFLAGS := -O2 -fno-math-errno -g
CFLAGS-Android += -DLAM_NO_GLFW -DLAM_GLES3
CFLAGS-iOS     += -DLAM_NO_GLFW -DLAM_GLES3
all := liblamina
PC_FILES := lamina.pc
WASM_SRCS := npm/wasm/lamina_wasm.c
WASM_GLOBAL_BASE := 1507328

-include ttypt/include.mk

_WIN_GLFW-Windows := third_party/glfw/lib/libglfw3.a
_WIN_GLFW_CFLAGS-Windows := -I${pwd}/third_party/glfw/include
WIN_GLFW := ${_WIN_GLFW-${SYS}}
CFLAGS += ${_WIN_GLFW_CFLAGS-${SYS}}
LDFLAGS-liblamina-Windows := -L${pwd}/third_party/glfw/lib -Wl,--export-all-symbols

third_party/glfw/lib/libglfw3.a:
	@set -e; \
	mkdir -p third_party/glfw-src; \
	if [ ! -f third_party/glfw-src/CMakeLists.txt ]; then \
		curl -fsSL https://github.com/glfw/glfw/archive/refs/tags/3.4.tar.gz -o third_party/glfw-3.4.tar.gz; \
		tar -xzf third_party/glfw-3.4.tar.gz -C third_party/glfw-src --strip-components=1; \
	fi; \
	mkdir -p third_party/glfw-build; \
	unset MAKEFLAGS MAKELEVEL DESTDIR; \
	cmake -S third_party/glfw-src -B third_party/glfw-build -G "MSYS Makefiles" \
		-DCMAKE_C_COMPILER=gcc \
		-DCMAKE_MAKE_PROGRAM=make \
		-DCMAKE_INSTALL_PREFIX="${pwd}/third_party/glfw" \
		-DBUILD_SHARED_LIBS=OFF \
		-DGLFW_BUILD_EXAMPLES=OFF -DGLFW_BUILD_TESTS=OFF -DGLFW_BUILD_DOCS=OFF; \
	cmake --build third_party/glfw-build -j4; \
	cmake --install third_party/glfw-build

src/glfw.o src/input.o src/input-glfw.o: ${WIN_GLFW}
lib/liblamina.${SO}: ${WIN_GLFW}

TEST_DIR := tests
TEST_NAMES := test_core test_textures test_tilemaps test_cam_3d \
	test_particle test_webgl test_mobile_input
TEST_BINS := ${TEST_NAMES:%=${TEST_DIR}/%${EXE}}
TEST_EXTRA-test_webgl := -DLAM_WEBGL_NATIVE -DLAM_NATIVE_CLIENT

${TEST_DIR}/fixtures/test_texture.png:
	@mkdir -p ${TEST_DIR}/fixtures 2>/dev/null || true
	@python3 ${TEST_DIR}/generate_fixtures.py 2>/dev/null || true

${TEST_DIR}/test_core${EXE}: ${TEST_DIR}/test_core.c
${TEST_DIR}/test_textures${EXE}: ${TEST_DIR}/test_textures.c
${TEST_DIR}/test_tilemaps${EXE}: ${TEST_DIR}/test_tilemaps.c
${TEST_DIR}/test_cam_3d${EXE}: ${TEST_DIR}/test_cam_3d.c
${TEST_DIR}/test_particle${EXE}: ${TEST_DIR}/test_particle.c
${TEST_DIR}/test_webgl${EXE}: ${TEST_DIR}/test_webgl.c
${TEST_DIR}/test_mobile_input${EXE}: ${TEST_DIR}/test_mobile_input.c
${TEST_BINS}: lib/liblamina.${SO}
	@mkdir -p ${@D}/fixtures 2>/dev/null || true
	${cc} -o $@ ${@:%${EXE}=%.c} ${TEST_EXTRA-${@:${TEST_DIR}/%${EXE}=%}} ${CFLAGS} -I${pwd}/include ${LDFLAGS} -L${pwd}/lib -llamina ${LDLIBS}

test-build: lib/liblamina.${SO} ${TEST_DIR}/fixtures/test_texture.png ${TEST_BINS}

test: test-build
	@if [ -z "$$DISPLAY" ] && [ ! -e /dev/fb0 ] && command -v xvfb-run >/dev/null 2>&1 && command -v Xvfb >/dev/null 2>&1; then \
		xvfb-run -a -s "-screen 0 1024x768x24" $(MAKE) run-tests; \
	else \
		$(MAKE) run-tests; \
	fi

run-tests:
	@set -e; for t in ${TEST_NAMES}; do \
		echo "Running $$t..."; \
		LD_LIBRARY_PATH=./lib ./${TEST_DIR}/$$t${EXE}; \
	done; \
	echo "All tests passed!"

# ── Mobile native static builds & GLES 3.0 compile verification ───────────────
GLES3_CHECK_SRCS := src/liblamina.c src/webgl_native.c \
	src/cam.c src/particle.c src/tile.c src/input.c src/input-mobile.c \
	src/android_egl.c

check-gles3:
	@mkdir -p build/gles3-check
	@set -e; for s in ${GLES3_CHECK_SRCS}; do \
		obj="build/gles3-check/$$(basename "$$s" .c).o"; \
		echo "  GLES3-CC $$s"; \
		${cc} -std=c11 -O2 -DLAM_GLES3 -DLAM_NO_GLFW -Wall -Wextra \
			-I${pwd}/include ${CFLAGS} -c "$$s" -o "$$obj"; \
	done
	@echo "check-gles3: OK (8 TUs compiled cleanly against GLES3/EGL headers)"

_LAM_ZIG_DEF != if [ -x "${HOME}/.local/zig/zig" ]; then echo "${HOME}/.local/zig/zig"; else echo zig; fi
ZIG ?= ${_LAM_ZIG_DEF}

check-android-arm64:
	@mkdir -p build/android-check/inc
	@ln -sfn /usr/include/GLES3 build/android-check/inc/GLES3
	@ln -sfn /usr/include/EGL build/android-check/inc/EGL
	@ln -sfn /usr/include/KHR build/android-check/inc/KHR
	@ln -sfn /usr/include/xxhash.h build/android-check/inc/xxhash.h
	@set -e; objs=""; for s in ${GLES3_CHECK_SRCS}; do \
		obj="build/android-check/$$(basename "$$s" .c).o"; \
		${ZIG} cc -target aarch64-linux-musl -std=c11 -O2 -fPIC -D__ANDROID__ -DLAM_GLES3 -DLAM_NO_GLFW \
			-Wall -Wextra -I${pwd}/include -I${HOME}/.local/include -Ibuild/android-check/inc \
			-c "$$s" -o "$$obj"; \
		objs="$$objs $$obj"; \
	done; \
	${ZIG} ar rcs build/android-check/liblamina-android-arm64.a $$objs
	@echo "check-android-arm64: OK (8 ARM64 TUs + static archive)"

ANDROID_API ?= 24
ANDROID_CC  ?= $(if ${ANDROID_NDK_HOME},${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android${ANDROID_API}-clang,${ZIG} cc -target aarch64-linux-android)
ANDROID_AR  ?= $(if ${ANDROID_NDK_HOME},${ANDROID_NDK_HOME}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-ar,${ZIG} ar)
ANDROID_SRCS := src/liblamina.c ${obj-common:%=src/%.c} src/android_egl.c

android-arm64:
	@mkdir -p build/android-arm64 lib
	@set -e; objs=""; \
	for s in ${ANDROID_SRCS}; do \
		obj="build/android-arm64/$$(basename "$$s" .c).o"; \
		echo "  ANDROID-CC $$s"; \
		${ANDROID_CC} -std=c11 -O2 -g0 -fno-ident -DNDEBUG -fPIC \
			-ffunction-sections -fdata-sections \
			-D__ANDROID__ -DLAM_GLES3 -DLAM_NO_GLFW \
			-I${pwd}/include ${ANDROID_CFLAGS} -c "$$s" -o "$$obj"; \
		objs="$$objs $$obj"; \
	done; \
	${ANDROID_AR} rcs lib/liblamina-android-arm64.a $$objs
	@echo "Built lib/liblamina-android-arm64.a"

IOS_MIN_VER ?= 15.0
IOS_SRCS_C  := src/liblamina.c ${obj-common:%=src/%.c}

ios-arm64:
	@mkdir -p build/ios-arm64 lib
	@set -e; \
	SDK=$$(xcrun --sdk iphoneos --show-sdk-path); \
	CC_IOS="xcrun --sdk iphoneos clang -arch arm64 -isysroot $$SDK -miphoneos-version-min=${IOS_MIN_VER}"; \
	objs=""; \
	for s in ${IOS_SRCS_C}; do \
		obj="build/ios-arm64/$$(basename "$$s" .c).o"; \
		echo "  IOS-CC $$s"; \
		$$CC_IOS -std=c11 -O2 -DLAM_GLES3 -DLAM_NO_GLFW \
			-I${pwd}/include ${CFLAGS} ${IOS_CFLAGS} -c "$$s" -o "$$obj"; \
		objs="$$objs $$obj"; \
	done; \
	echo "  IOS-OBJC src/ios_gl.m"; \
	$$CC_IOS -fobjc-arc -O2 -DLAM_GLES3 -DLAM_NO_GLFW \
		-I${pwd}/include ${CFLAGS} ${IOS_CFLAGS} -c src/ios_gl.m -o build/ios-arm64/ios_gl.o; \
	objs="$$objs build/ios-arm64/ios_gl.o"; \
	xcrun --sdk iphoneos libtool -static -o lib/liblamina-ios-arm64.a $$objs
	@echo "Built lib/liblamina-ios-arm64.a"

EXAMPLES_DIR := examples
EXAMPLE_NAMES := 01_basic_rendering 02_textures 04_tilemaps
EXAMPLE_BINS := ${EXAMPLE_NAMES:%=${EXAMPLES_DIR}/%${EXE}}

${EXAMPLES_DIR}/01_basic_rendering${EXE}: ${EXAMPLES_DIR}/01_basic_rendering.c
${EXAMPLES_DIR}/02_textures${EXE}: ${EXAMPLES_DIR}/02_textures.c
${EXAMPLES_DIR}/04_tilemaps${EXE}: ${EXAMPLES_DIR}/04_tilemaps.c
${EXAMPLE_BINS}: lib/liblamina.${SO}
	@mkdir -p ${@D} 2>/dev/null || true
	${cc} -o $@ ${@:%${EXE}=%.c} ${CFLAGS} -I${pwd}/include ${LDFLAGS} -L${pwd}/lib -llamina ${LDLIBS}

examples: lib/liblamina.${SO} ${EXAMPLE_BINS}

.PHONY: test test-build run-tests examples check-gles3 check-android-arm64 android-arm64 ios-arm64
