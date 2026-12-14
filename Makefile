CXX ?= g++
CXXFLAGS ?= -O3 -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude

all: rayforge

rayforge: src/main.cpp $(wildcard include/rayforge/*.hpp)
	$(CXX) $(CXXFLAGS) src/main.cpp -o rayforge

test_rayforge: tests/test_rayforge.cpp $(wildcard include/rayforge/*.hpp)
	$(CXX) $(CXXFLAGS) tests/test_rayforge.cpp -o test_rayforge

test: test_rayforge
	./test_rayforge

asan:
	$(CXX) -O1 -g -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude \
		-fsanitize=address,undefined -fno-omit-frame-pointer \
		tests/test_rayforge.cpp -o /tmp/rayforge_test_asan
	/tmp/rayforge_test_asan

demo: rayforge
	./rayforge --scene showcase --width 960 --samples 128 --depth 16 --out docs/showcase.png
	./rayforge --scene field --width 960 --samples 64 --depth 12 --out docs/field.png

clean:
	rm -f rayforge test_rayforge

.PHONY: all test asan demo clean
