# Host tests for the MosaicoChan board code. They build the board headers
# against small stubs of ESP-IDF and FreeRTOS, so they run on any machine with
# a C++23 compiler: make -C firmware/tests
CXX ?= g++
CXXFLAGS ?= -std=c++23 -Wall -Wextra -Werror -O1 -g
BOARD := ../boards/mosaicochan
INCLUDES := -Istubs -I$(BOARD) -I.
TESTS := test_servo_neck test_session_watch test_head_events test_head_gestures test_head_sensors

.PHONY: all clean
all: $(TESTS:%=build/%)
	@for t in $^; do echo "== $$t"; ./$$t || exit 1; done

build/%: %.cc $(wildcard $(BOARD)/*.h $(BOARD)/*.cc) $(wildcard stubs/*.h stubs/*/*.h) fake_scs.h test_main.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $< -o $@

clean:
	rm -rf build
