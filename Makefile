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
        src/enemy.cpp src/pickup.cpp src/pixelterrain.cpp src/audiomanager.cpp src/editor.cpp
OBJS := $(patsubst src/%.cpp,build/%.o,$(SRCS))
TARGET := IronMeridian

.PHONY: all run clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

run: all
	./$(TARGET)

clean:
	rm -rf build $(TARGET)

test:
	@echo "No dedicated test target configured for VS2022 build."
