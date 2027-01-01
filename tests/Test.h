#pragma once

#include <cstdio>
#include <string>
#include <vector>

namespace Test {

struct Case {
    const char* Name;
    void (*Function)();
};

inline std::vector<Case>& Registry()
{
    static std::vector<Case> cases;
    return cases;
}

inline bool Register(const char* name, void (*function)())
{
    Registry().push_back({name, function});
    return true;
}

inline int& CurrentFailures()
{
    static int failures = 0;
    return failures;
}

inline void Fail(const char* file, int line, const std::string& message)
{
    std::printf("    %s:%d: %s\n", file, line, message.c_str());
    ++CurrentFailures();
}

} // namespace Test

#define TEST(name)                                                                                 \
    static void name();                                                                            \
    [[maybe_unused]] static const bool name##Registered = ::Test::Register(#name, &name);          \
    static void name()

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond))                                                                               \
            ::Test::Fail(__FILE__, __LINE__, "CHECK(" #cond ") failed");                           \
    } while (false)

#define CHECK_EQ(a, b)                                                                             \
    do {                                                                                           \
        const auto lhs_ = (a);                                                                     \
        const auto rhs_ = (b);                                                                     \
        if (!(lhs_ == rhs_))                                                                       \
            ::Test::Fail(__FILE__, __LINE__, "CHECK_EQ(" #a ", " #b ") failed");                   \
    } while (false)
