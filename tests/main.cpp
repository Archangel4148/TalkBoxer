#include "harness.hpp"

#include <iostream>

int main() {
    int failed = 0;
    const auto& tests = talkbox::test::registry();
    for (const talkbox::test::TestCase& test : tests) {
        talkbox::test::failures().clear();
        test.run();
        if (talkbox::test::failures().empty()) {
            std::cout << "ok   " << test.name << "\n";
            continue;
        }
        ++failed;
        std::cout << "FAIL " << test.name << "\n";
        for (const std::string& message : talkbox::test::failures()) {
            std::cout << "  " << message << "\n";
        }
    }

    const int passed = static_cast<int>(tests.size()) - failed;
    std::cout << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
