#include "TestFramework.h"

namespace minispice::testing {

int runAll(const std::string& binaryName) {
  std::vector<TestCase>& tests = registry();
  std::cout << "[" << binaryName << "] running " << tests.size()
            << " test(s)\n";

  int failedTests = 0;
  for (const TestCase& test : tests) {
    const int before = failureCount();
    std::cout << "  " << test.suite << "." << test.name << " ... ";
    std::cout.flush();

    try {
      test.function();
    } catch (const std::exception& e) {
      reportFailure(__FILE__, __LINE__,
                    "unexpected exception: " + std::string(e.what()));
    } catch (...) {
      reportFailure(__FILE__, __LINE__, "unexpected non-standard exception");
    }

    if (failureCount() == before) {
      std::cout << "ok\n";
    } else {
      std::cout << "FAILED\n";
      ++failedTests;
    }
  }

  if (failedTests == 0) {
    std::cout << "[" << binaryName << "] all " << tests.size()
              << " test(s) passed\n";
    return EXIT_SUCCESS;
  }
  std::cout << "[" << binaryName << "] " << failedTests << " of "
            << tests.size() << " test(s) FAILED\n";
  return EXIT_FAILURE;
}

}  // namespace minispice::testing

int main(int argc, char** argv) {
  const std::string name = (argc > 0) ? argv[0] : "tests";
  return minispice::testing::runAll(name);
}
