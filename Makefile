CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -O2
.PHONY: test app dmg install
build/tests: Data/common.tsv Data/lexicon.tsv Data/idioms.tsv Data/parts.tsv Data/frequency.tsv Data/context.tsv Tests/ShortWords.hpp Tests/ManageTests.hpp Core/Context.hpp Tests/Generated.hpp Core/Spelling.hpp Tests/SpellingTests.hpp Core/Keys.h Tests/InputTests.hpp Tests/Baseline.hpp Tests/BridgeTests.hpp Tests/ModeTests.hpp Tests/Cell.hpp Core/Bridge.h Tests/PersonalTests.hpp Tests/CoreTests.cpp Core/Engine.cpp Core/Pack.cpp Core/Cells.cpp Core/Modes.cpp Core/Pack.hpp Core/Cells.hpp Core/Modes.hpp Core/Limits.hpp Core/Personal.cpp Core/Bridge.cpp Core/Engine.hpp Core/Personal.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) Core/Engine.cpp Core/Pack.cpp Core/Cells.cpp Core/Modes.cpp Core/Personal.cpp Core/Bridge.cpp Tests/CoreTests.cpp -o $@
build/layout-test: Tests/CandidateLayout.cpp Mac/CandidateLayout.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) Tests/CandidateLayout.cpp -o $@
test: build/tests build/layout-test
	./build/layout-test
	./build/tests
	python3 Tests/privacy.py
	python3 Tests/contrast.py
app: test
	bash Tools/build.sh
dmg: app
	bash Tools/dmg.sh
install: app
	bash Tools/install.sh

.PHONY: replay
replay: build/replay
	./build/replay
build/replay: Tests/Replay.cpp Core/Engine.cpp Core/Pack.cpp Core/Cells.cpp Core/Modes.cpp Core/Pack.hpp Core/Cells.hpp Core/Modes.hpp Core/Engine.hpp Core/Context.hpp Core/Personal.cpp Core/Personal.hpp Core/Spelling.hpp Core/Keys.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -I. Core/Engine.cpp Core/Pack.cpp Core/Cells.cpp Core/Modes.cpp Core/Personal.cpp Tests/Replay.cpp -o $@

# Random input under sanitizers. Seeds run side by side, about 20 seconds in all.
.PHONY: fuzz
FUZZ_SECONDS ?= 20
FUZZ_SEEDS ?= 1 2 3 4
fuzz: build/fuzz
	@pids=; for seed in $(FUZZ_SEEDS); do ./build/fuzz $$seed $(FUZZ_SECONDS) & pids="$$pids $$!"; done; \
	status=0; for pid in $$pids; do wait $$pid || status=1; done; exit $$status
build/fuzz: Tests/Fuzz.cpp $(wildcard Core/*)
	mkdir -p build
	$(CXX) $(CXXFLAGS) -g -fsanitize=address,undefined -fno-sanitize-recover=all Core/*.cpp Tests/Fuzz.cpp -o $@

# Key to candidate window with synthetic input. Shows a window for a few seconds.
.PHONY: latency
latency:
	bash Tests/latency.sh
