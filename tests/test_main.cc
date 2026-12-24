#include "test.h"

// runs every registered test, prints ok / FAIL for each and a summary
int main() {
    int failed = 0;
    for (const test_case& t : registry()) {
        current_failures() = 0;
        t.fn();
        if (current_failures() == 0) {
            std::cout << "ok   " << t.name << '\n';
        } else {
            std::cout << "FAIL " << t.name << " (" << current_failures() << " checks)\n";
            failed++;
        }
    }
    std::cout << (registry().size() - failed) << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
