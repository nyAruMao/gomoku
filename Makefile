CXX := clang++
CXXFLAGS := -std=c++20 -O3
BUILD := build
INC := inc
SRC := src

CPPFLAGS += -I$(INC) $(shell pkg-config --cflags ncursesw)
LDLIBS += $(shell pkg-config --libs ncursesw)
COMMON := $(SRC)/eval.cc $(SRC)/game.cc $(SRC)/render.cc $(SRC)/search.cc $(SRC)/tui.cc
HEADERS := $(wildcard $(INC)/*.hpp)

.PHONY: all bench clean

all: $(BUILD)/demo

$(BUILD):
	@mkdir -p $(BUILD)

$(BUILD)/demo: $(SRC)/main.cc $(COMMON) $(HEADERS) Makefile | $(BUILD)
	@$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SRC)/main.cc $(COMMON) $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD)/search_bench: $(SRC)/main.cc $(COMMON) $(HEADERS) Makefile | $(BUILD)
	@$(CXX) $(CPPFLAGS) $(CXXFLAGS) -g -fno-omit-frame-pointer -DBENCH $(SRC)/main.cc $(COMMON) $(LDFLAGS) $(LDLIBS) -o $@

bench: $(BUILD)/search_bench
	@mkdir -p .bench
	@perf record -F 999 --call-graph fp -o .bench/perf.data -- $(BUILD)/search_bench > .bench/record.log 2>&1 || { cat .bench/record.log >&2; exit 1; }
	@perf report --no-children -g none --sort symbol -i .bench/perf.data

clean:
	rm -rf $(BUILD)
