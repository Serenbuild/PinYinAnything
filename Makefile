CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -O2
.PHONY: test app dmg install
build/tests: Data/common.tsv Tests/ShortWords.hpp Tests/ManageTests.hpp Core/Context.hpp Tests/Generated.hpp Core/Spelling.hpp Tests/SpellingTests.hpp Core/Keys.h Tests/InputTests.hpp Tests/Baseline.hpp Tests/BridgeTests.hpp Core/Bridge.h Tests/PersonalTests.hpp Tests/CoreTests.cpp Core/Engine.cpp Core/Personal.cpp Core/Bridge.cpp Core/Engine.hpp Core/Personal.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) Core/Engine.cpp Core/Personal.cpp Core/Bridge.cpp Tests/CoreTests.cpp -o $@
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
build/replay: Tests/Replay.cpp Core/Engine.cpp Core/Engine.hpp Core/Context.hpp Core/Personal.cpp Core/Personal.hpp Core/Spelling.hpp Core/Keys.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -I. Core/Engine.cpp Core/Personal.cpp Tests/Replay.cpp -o $@
