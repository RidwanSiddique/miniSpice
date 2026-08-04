/// \file main.cpp
/// \brief Command-line front end: minispice <netlist> [options]
#include <cstdlib>
#include <exception>
#include <iomanip>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "minispice/Circuit.h"
#include "minispice/DcAnalysis.h"
#include "minispice/LinearSolver.h"
#include "minispice/MnaSystem.h"
#include "minispice/Parser.h"

namespace {

void printUsage(std::ostream& os) {
  os << "MiniSPICE - a from-scratch circuit simulator\n\n"
        "Usage:\n"
        "  minispice <netlist.sp> [options]\n\n"
        "Options:\n"
        "  --matrix     print the assembled MNA system before solving\n"
        "  --help       show this message\n\n"
        "Example:\n"
        "  minispice examples/divider.sp --matrix\n";
}

/// Prints a value with an engineering suffix, so 0.005 reads as "5 mA" rather
/// than "0.005000". Small touch; it is what makes output readable at a glance.
std::string formatEngineering(double value, const char* unit) {
  struct Scale {
    double factor;
    const char* prefix;
  };
  static const Scale kScales[] = {
      {1e9, "G"}, {1e6, "M"}, {1e3, "k"},  {1.0, ""},
      {1e-3, "m"}, {1e-6, "u"}, {1e-9, "n"}, {1e-12, "p"},
  };

  const double magnitude = std::abs(value);
  if (magnitude == 0.0) {
    return std::string("0 ") + unit;
  }
  for (const Scale& scale : kScales) {
    if (magnitude >= scale.factor) {
      std::ostringstream out;
      out << std::fixed << std::setprecision(6) << value / scale.factor << " "
          << scale.prefix << unit;
      return out.str();
    }
  }
  std::ostringstream out;
  out << value << " " << unit;
  return out.str();
}

}  // namespace

int main(int argc, char** argv) {
  const std::vector<std::string> args(argv + 1, argv + argc);

  std::string netlistPath;
  bool showMatrix = false;

  for (const std::string& arg : args) {
    if (arg == "--help" || arg == "-h") {
      printUsage(std::cout);
      return EXIT_SUCCESS;
    }
    if (arg == "--matrix") {
      showMatrix = true;
    } else if (!arg.empty() && arg[0] == '-') {
      std::cerr << "minispice: unknown option '" << arg << "'\n";
      printUsage(std::cerr);
      return EXIT_FAILURE;
    } else if (netlistPath.empty()) {
      netlistPath = arg;
    } else {
      std::cerr << "minispice: more than one netlist given\n";
      return EXIT_FAILURE;
    }
  }

  if (netlistPath.empty()) {
    printUsage(std::cerr);
    return EXIT_FAILURE;
  }

  // One try block at the top level. Errors deep in the parser and solver are
  // reported by throwing; nothing in between has to check a return code or
  // thread an error object through, which is why the code below reads cleanly.
  try {
    const minispice::Circuit circuit = minispice::parseNetlistFile(netlistPath);

    std::cout << "Circuit: " << circuit.title() << "\n"
              << "  devices: " << circuit.deviceCount()
              << ", nodes: " << circuit.nodeCount()
              << ", branch unknowns: " << circuit.branchCount()
              << ", system size: " << circuit.systemSize() << "\n\n";

    if (showMatrix) {
      std::cout << "MNA system [ A | b ]:\n" << circuit.buildSystem() << "\n";
    }

    const minispice::DcSolution solution =
        minispice::solveOperatingPoint(circuit);

    std::cout << "DC operating point\n"
              << "------------------\n";
    for (const auto& [name, volts] : solution.nodeVoltages()) {
      // Structured bindings (C++17): unpacks the pair into two named variables.
      std::cout << "  v(" << name << ") = " << formatEngineering(volts, "V")
                << "\n";
    }
    if (!solution.branchCurrents().empty()) {
      std::cout << "\n";
      for (const auto& [name, amps] : solution.branchCurrents()) {
        std::cout << "  i(" << name << ") = " << formatEngineering(amps, "A")
                  << "\n";
      }
      std::cout << "\n  (positive current flows into the n+ terminal, so a "
                   "source delivering\n   power reads negative)\n";
    }
    return EXIT_SUCCESS;

  } catch (const minispice::SingularMatrixError& e) {
    std::cerr << "minispice: singular system: " << e.what() << "\n";
    return EXIT_FAILURE;
  } catch (const minispice::ParseError& e) {
    std::cerr << "minispice: " << netlistPath << ":" << e.what() << "\n";
    return EXIT_FAILURE;
  } catch (const std::exception& e) {
    // Catching by const reference is the rule: catching by value slices the
    // exception down to the static type and loses the real message.
    std::cerr << "minispice: " << e.what() << "\n";
    return EXIT_FAILURE;
  }
}
