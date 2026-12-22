CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -Iinclude -Isrc
BUILD := build
INDEX := $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/trie_*.cpp src/radix_*.cpp))
EXPERIMENT := $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/experiment*.cpp))
REAL := $(patsubst src/%.cpp,$(BUILD)/%.o,$(wildcard src/real_data*.cpp))
EXAMPLES := trie_insert trie_queries trie_delete radix_compression radix_prefix_split radix_branching radix_delete_merge operation_counts structure_comparison sibling_scan qac_demo
.PHONY: all test clean
all: $(BUILD)/local_lab $(BUILD)/phase2_experiment $(BUILD)/phase2_real_data $(BUILD)/phase2_tests $(BUILD)/phase2_structure_checks $(BUILD)/phase2_acceptance $(BUILD)/sibling_rank_validation $(BUILD)/sibling_benchmark $(BUILD)/peak_memory $(addprefix $(BUILD)/,$(EXAMPLES))
$(BUILD):
	mkdir -p $@
$(BUILD)/%.o: src/%.cpp $(wildcard include/*.hpp src/*.hpp) | $(BUILD)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
$(BUILD)/local_lab: app/main.cpp $(INDEX) $(filter-out $(BUILD)/experiment.o,$(EXPERIMENT)) $(BUILD)/real_data_io.o $(BUILD)/real_data_wordlist.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/phase2_experiment: $(EXPERIMENT) $(INDEX)
	$(CXX) $(CXXFLAGS) $^ -o $@
$(BUILD)/phase2_real_data: $(REAL) $(INDEX)
	$(CXX) $(CXXFLAGS) $^ -o $@
$(BUILD)/phase2_tests: tests/test_core.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/phase2_structure_checks: tests/test_structure_invariants.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/phase2_acceptance: tests/test_acceptance.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/sibling_rank_validation: tests/test_sibling_rank.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/peak_memory: benchmarks/peak_memory.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/sibling_benchmark: benchmarks/sibling_benchmark.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
$(BUILD)/%: examples/%.cpp $(INDEX)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $^ -o $@
test: all
	$(BUILD)/phase2_tests
	$(BUILD)/phase2_structure_checks
	$(BUILD)/phase2_experiment --mode self-test --input results
	$(BUILD)/phase2_real_data --mode self-test
	$(BUILD)/phase2_acceptance
	$(BUILD)/sibling_rank_validation $(BUILD)/sibling_rank_validation.csv
	@echo "All six test groups passed."
clean:
	rm -rf $(BUILD)
