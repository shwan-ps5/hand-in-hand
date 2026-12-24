# Desktop build (SDL2 + OpenGL 4.6). Console: bash ps5/build.sh
CXX      ?= g++
CXXFLAGS ?= -O3 -g
FLAGS     = $(CXXFLAGS) -std=c++17 -Wall -Wextra
SRCS = game/main.cpp game/sound.cpp core/pond.cpp render/render.cpp render/post.cpp platform/platform_sdl.cpp
OBJS = $(SRCS:%.cpp=build/obj/%.o)

build/hand: $(OBJS)
	$(CXX) -o $@ $(OBJS) $(shell pkg-config --libs sdl2 gl) -lm -lpthread
build/obj/%.o: %.cpp $(wildcard */*.h) core/levels.inc
	@mkdir -p $(dir $@)
	$(CXX) $(FLAGS) $(shell pkg-config --cflags sdl2) -c $< -o $@
play: build/hand
	./build/hand $(ARGS)
build/test: tests/test.cpp core/pond.cpp core/pond.h core/bot.h core/levels.inc
	@mkdir -p build
	$(CXX) $(FLAGS) -o $@ tests/test.cpp core/pond.cpp -lpthread
build/sounds: tests/sounds.cpp game/sound.cpp game/sound.h
	$(CXX) $(FLAGS) -o $@ tests/sounds.cpp game/sound.cpp
test: build/test build/sounds
	./build/sounds
	./build/test
