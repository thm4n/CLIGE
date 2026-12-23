# Thin wrapper around CMake. The real build lives in CMakeLists.txt.
#
#   make                 build the library
#   make examples        build the library and the example programs
#   make test            build everything and run the unit tests
#   sudo make install    install headers and library (PREFIX=/usr/local)
#   make clean           remove the build directory
#
# Options:  make BUILD_TYPE=Debug   make BUILD_DIR=out   make PREFIX=$HOME/.local
#           make test SANITIZE=ON BUILD_DIR=build-asan   (memory and undefined-behavior checks)

BUILD_DIR  ?= build
BUILD_TYPE ?= Release
PREFIX     ?= /usr/local
SANITIZE   ?= OFF

.PHONY: all lib examples test install clean configure

all: lib

configure:
	cmake -S . -B $(BUILD_DIR) \
		-DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
		-DCMAKE_INSTALL_PREFIX=$(PREFIX) \
		-DCLIGE_SANITIZE=$(SANITIZE)

lib: configure
	cmake --build $(BUILD_DIR) --target clige

examples: configure
	cmake --build $(BUILD_DIR)

test: configure
	cmake --build $(BUILD_DIR)
	ctest --test-dir $(BUILD_DIR) --output-on-failure

install: lib
	cmake --install $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR)
