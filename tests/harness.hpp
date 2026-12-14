#pragma once

#include <sstream>
#include <string>
#include <vector>

namespace talkbox::test {

inline std::vector<std::string>& failures() {
    static std::vector<std::string> messages;
    return messages;
}

inline void recordFailure(const std::string& message) { failures().push_back(message); }

inline void expect(bool condition, const char* expression, const char* file, int line) {
    if (condition) {
        return;
    }
    std::ostringstream message;
    message << file << ":" << line << ": " << expression;
    recordFailure(message.str());
}

template <typename Actual, typename Expected>
inline void expectEq(const Actual& actual,
                      const Expected& expected,
                      const char* actualExpr,
                      const char* expectedExpr,
                      const char* file,
                      int line) {
    if (actual == expected) {
        return;
    }
    std::ostringstream message;
    message << file << ":" << line << ": " << actualExpr << " == " << expectedExpr << " (" << actual
            << " vs " << expected << ")";
    recordFailure(message.str());
}

struct TestCase {
    const char* name;
    void (*run)();
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, void (*run)()) { registry().push_back(TestCase{name, run}); }
};

}  // namespace talkbox::test

#define EXPECT(expression) ::talkbox::test::expect(static_cast<bool>(expression), #expression, __FILE__, __LINE__)

#define EXPECT_EQ(actual, expected) \
    ::talkbox::test::expectEq((actual), (expected), #actual, #expected, __FILE__, __LINE__)

#define TEST(name)                                      \
    static void name();                                 \
    static const ::talkbox::test::Registrar reg_##name( \
        #name, &name);                                  \
    static void name()
