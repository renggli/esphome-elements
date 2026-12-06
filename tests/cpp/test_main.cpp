#include <iostream>

#include "test_framework.h"

int main() {
  int passed = 0;
  int failed = 0;

  for (const auto& tc : elements_test::registry()) {
    elements_test::reset_mocks();
    elements_test::TestContext ctx;
    tc.func(ctx);
    if (ctx.failures == 0) {
      passed++;
    } else {
      failed++;
      std::cerr << "[FAIL] " << tc.suite << "." << tc.name << "\n";
      for (const auto& msg : ctx.messages) {
        std::cerr << "  " << msg << "\n";
      }
    }
  }

  std::cout << "Ran " << (passed + failed) << " C++ tests: " << passed
            << " passed, " << failed << " failed.\n";
  return failed == 0 ? 0 : 1;
}
