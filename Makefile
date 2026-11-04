# Makefile for Iron Meridian (SDL3 C++17, Linux optional build)
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -Isrc
LDFLAGS  ?=

# SDL3 (required)
SDL_CFLAGS := $(shell pkg-config --cflags sdl3 2>/dev/null)
SDL_LIBS   := $(shell pkg-config --libs sdl3 2>/dev/null)

# Optional dependencies (auto-detected)
HAVE_TTF   := $(shell pkg-config --exists sdl3-ttf 2>/dev/null && echo 1)
HAVE_IMAGE := $(shell pkg-config --exists sdl3-image 2>/dev/null && echo 1)

CXXFLAGS += $(SDL_CFLAGS)
LDFLAGS  += $(SDL_LIBS)

ifeq ($(HAVE_TTF),1)
  CXXFLAGS += -DHAVE_SDL_TTF $(shell pkg-config --cflags sdl3-ttf)
  LDFLAGS  += $(shell pkg-config --libs sdl3-ttf)
endif

ifeq ($(HAVE_IMAGE),1)
  CXXFLAGS += -DHAVE_SDL_IMAGE $(shell pkg-config --cflags sdl3-image)
  LDFLAGS  += $(shell pkg-config --libs sdl3-image)
endif

SRCS := src/main.cpp src/game.cpp src/entity.cpp src/player.cpp src/file_manager.cpp \
        src/tilemap.cpp src/projectile.cpp src/projectile_pool.cpp src/particle.cpp \
        src/enemy.cpp src/pickup.cpp src/pixelterrain.cpp src/audiomanager.cpp src/editor.cpp \
        src/levelgen.cpp
OBJS := $(patsubst src/%.cpp,build/%.o,$(SRCS))
TARGET := IronMeridian

# Vendored libxmp (module music: XM/MOD/IT/...). Built static via CMake.
XMP_DIR   := third_party/libxmp
XMP_BUILD := $(XMP_DIR)/build
XMP_LIB   := $(XMP_BUILD)/libxmp.a
CXXFLAGS  += -I$(XMP_DIR)/include -DHAVE_LIBXMP
LDFLAGS   += $(XMP_LIB)

.PHONY: all run clean test smoke

all: $(TARGET)

$(XMP_LIB):
	cmake -S $(XMP_DIR) -B $(XMP_BUILD) -DBUILD_SHARED=OFF -DCMAKE_BUILD_TYPE=Release -DLIBXMP_TESTS=OFF
	cmake --build $(XMP_BUILD) -j

$(TARGET): $(OBJS) $(XMP_LIB)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

run: all
	./$(TARGET)

clean:
	rm -rf build $(TARGET)

test:
	@mkdir -p build
	$(CXX) -std=c++17 -Wall -Wextra -Wpedantic -Isrc $(SDL_CFLAGS) -DHAVE_SDL_TTF \
		test_tilemap.cpp src/tilemap.cpp src/editor.cpp src/pixelterrain.cpp src/levelgen.cpp \
		$(LDFLAGS) -o build/test_tilemap
	./build/test_tilemap

# Headless end-to-end smoke test: runs the real game for N frames with dummy
# drivers and fails if the level is empty/disconnected or the frame is blank.
smoke: all
	SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./$(TARGET) --validate --frames 120
