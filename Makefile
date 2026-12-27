CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -O2
.PHONY: test app dmg install
build/tests: Tests/ShortWords.hpp Tests/ManageTests.hpp Core/Context.hpp Tests/Generated.hpp Core/Spelling.hpp Tests/SpellingTests.hpp Core/Keys.h Tests/InputTests.hpp Tests/Baseline.hpp Tests/BridgeTests.hpp Core/Bridge.h Tests/PersonalTests.hpp Tests/CoreTests.cpp Core/Engine.cpp Core/Personal.cpp Core/Bridge.cpp Core/Engine.hpp Core/Personal.hpp
	mkdir -p build
	$(CXX) $(CXXFLAGS) Core/Engine.cpp Core/Personal.cpp Core/Bridge.cpp Tests/CoreTests.cpp -o $@
test: build/tests
	./build/tests
	python3 Tests/privacy.py
	python3 Tests/contrast.py
app: test
	bash Tools/build.sh
dmg: app
	bash Tools/dmg.sh
install: app
	bash Tools/install.sh
