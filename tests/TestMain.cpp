#include <cstring>

#include "Test.h"

int main(int argc, char** argv)
{
    const char* filter_ = argc > 1 ? argv[1] : nullptr;
    int ran_ = 0;
    int failed_ = 0;
    for (const Test::Case& test_ : Test::Registry()) {
        if (filter_ && !std::strstr(test_.Name, filter_))
            continue;
        ++ran_;
        Test::CurrentFailures() = 0;
        test_.Function();
        const bool passed_ = Test::CurrentFailures() == 0;
        std::printf("[%s] %s\n", passed_ ? " OK " : "FAIL", test_.Name);
        if (!passed_)
            ++failed_;
    }
    std::printf("%d tests, %d failed\n", ran_, failed_);
    if (filter_ && ran_ == 0) {
        std::printf("No test name contains \"%s\"\n", filter_);
        return 1;
    }
    return failed_ == 0 ? 0 : 1;
}
