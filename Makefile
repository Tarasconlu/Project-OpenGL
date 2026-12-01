CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Isrc -DGLM_ENABLE_EXPERIMENTAL

# Support both Flatpak/Freedesktop SDK (/run/host/usr/...) and standard Linux hosts
ifneq ($(wildcard /run/host/usr/include),)
	CXXFLAGS += -I/run/host/usr/include
endif

ifneq ($(wildcard /run/host/usr/lib64/libglfw.so),)
	LDFLAGS = -lGL /run/host/usr/lib64/libglfw.so /run/host/usr/lib64/libGLEW.so -Wl,-rpath,/usr/lib/x86_64-linux-gnu:/run/host/usr/lib64
else
	LDFLAGS = -lGL -lglfw -lGLEW
endif

TARGET = rubiks_scene
SRCS = $(wildcard src/*.cpp)
OBJS = $(SRCS:src/%.cpp=build/%.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET) $(LDFLAGS)

build/%.o: src/%.cpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

build:
	mkdir -p build

run: $(TARGET)
	./$(TARGET)

clean:
	rm -rf build $(TARGET)

.PHONY: all run clean
