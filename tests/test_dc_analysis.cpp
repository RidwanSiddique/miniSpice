/// \file test_dc_analysis.cpp
/// \brief End-to-end DC tests against circuits solved by hand.
///
/// Every expected number in this file was derived on paper before the code ran.
/// A test that was written by pasting in whatever the program printed proves
/// only that the program is deterministic.
#include <stdexcept>

#include "TestFramework.h"
#include "minispice/DcAnalysis.h"
#include "minispice/LinearSolver.h"
#include "minispice/Parser.h"

using minispice::Circuit;
using minispice::DcSolution;
using minispice::SingularMatrixError;
using minispice::parseNetlistString;
using minispice::solveOperatingPoint;

namespace {
DcSolution solve(const std::string& netlist) {
  const Circuit circuit = parseNetlistString(netlist);
  return solveOperatingPoint(circuit);
}
}  // namespace

TEST(Dc, VoltageDivider) {
  //   V1 = 10 V, R1 = R2 = 1 k
  //   v(mid) = 10 * R2/(R1+R2) = 5 V
  //   i      = 10 / 2k = 5 mA, flowing out of V1's + terminal, so i(V1) = -5 mA
  const DcSolution s = solve(
      "Voltage divider\n"
      "V1 in 0 DC 10\n"
      "R1 in mid 1k\n"
      "R2 mid 0 1k\n"
      ".end\n");

  CHECK_NEAR(s.voltage("in"), 10.0, 1e-12);
  CHECK_NEAR(s.voltage("mid"), 5.0, 1e-12);
  CHECK_NEAR(s.voltage("0"), 0.0, 0.0);
  CHECK_NEAR(s.current("v1"), -5e-3, 1e-15);
}

TEST(Dc, UnequalDivider) {
  //   v(mid) = 12 * 3k/(1k+3k) = 9 V ; i = 12/4k = 3 mA
  const DcSolution s = solve(
      "Unequal divider\n"
      "V1 in 0 12\n"
      "R1 in mid 1k\n"
      "R2 mid 0 3k\n");

  CHECK_NEAR(s.voltage("mid"), 9.0, 1e-12);
  CHECK_NEAR(s.current("v1"), -3e-3, 1e-15);
}

TEST(Dc, CurrentSourceIntoResistor) {
  //   1 mA forced into node 'a' through 1 k gives 1 V. Ohm's law, one node.
  const DcSolution s = solve(
      "Current source\n"
      "I1 0 a DC 1m\n"
      "R1 a 0 1k\n");

  CHECK_NEAR(s.voltage("a"), 1.0, 1e-12);
}

TEST(Dc, CurrentSourceDirectionIsSpiceConvention) {
  //   I1 a 0 1m draws current out of node 'a', so 'a' sits below ground.
  const DcSolution s = solve(
      "Current source direction\n"
      "I1 a 0 DC 1m\n"
      "R1 a 0 1k\n");

  CHECK_NEAR(s.voltage("a"), -1.0, 1e-12);
}

TEST(Dc, ParallelResistorsShareCurrent) {
  //   Geq = 1/1k + 1/2k = 1.5 mS ; v = 3 mA / 1.5 mS = 2 V
  const DcSolution s = solve(
      "Parallel resistors\n"
      "I1 0 a 3m\n"
      "R1 a 0 1k\n"
      "R2 a 0 2k\n");

  CHECK_NEAR(s.voltage("a"), 2.0, 1e-12);
}

TEST(Dc, TwoVoltageSourcesInSeriesWithAResistor) {
  //   v(a) = 5, v(b) = 2, so 3 V across 1 k gives 3 mA flowing a -> b.
  //   KCL at a: i(V1) + 3 mA = 0  => i(V1) = -3 mA
  //   KCL at b: i(V2) - 3 mA = 0  => i(V2) = +3 mA
  const DcSolution s = solve(
      "Two sources\n"
      "V1 a 0 DC 5\n"
      "V2 b 0 DC 2\n"
      "R1 a b 1k\n");

  CHECK_NEAR(s.voltage("a"), 5.0, 1e-12);
  CHECK_NEAR(s.voltage("b"), 2.0, 1e-12);
  CHECK_NEAR(s.current("v1"), -3e-3, 1e-15);
  CHECK_NEAR(s.current("v2"),  3e-3, 1e-15);
}

TEST(Dc, ResistiveLadder) {
  //   V1 = 12 V at node 1.
  //   R3 + R4 = 7k, in parallel with R2 = 2k  ->  14/9 k
  //   v(2) = 12 * (14/9) / (1 + 14/9) = 12 * 14/23 = 168/23 = 7.304348 V
  //   v(3) = v(2) * 4/7                            =  96/23 = 4.173913 V
  //   i(V1) = -12 / (23/9 k)                       = -108/23 mA
  const DcSolution s = solve(
      "Resistive ladder\n"
      "V1 1 0 DC 12\n"
      "R1 1 2 1k\n"
      "R2 2 0 2k\n"
      "R3 2 3 3k\n"
      "R4 3 0 4k\n");

  CHECK_NEAR(s.voltage("1"), 12.0, 1e-12);
  CHECK_NEAR(s.voltage("2"), 168.0 / 23.0, 1e-10);
  CHECK_NEAR(s.voltage("3"),  96.0 / 23.0, 1e-10);
  CHECK_NEAR(s.current("v1"), -108.0 / 23.0 * 1e-3, 1e-14);
}

TEST(Dc, SuperpositionOfTwoCurrentSources) {
  //   Node a: 2 mA in from I1, 1 mA out via I2, through 1k to ground.
  //   v(a) = (2m - 1m) * 1k = 1 V
  const DcSolution s = solve(
      "Superposition\n"
      "I1 0 a 2m\n"
      "I2 a 0 1m\n"
      "R1 a 0 1k\n");

  CHECK_NEAR(s.voltage("a"), 1.0, 1e-12);
}

TEST(Dc, CapacitorDoesNotAffectTheOperatingPoint) {
  //   The capacitor is an open circuit at DC, so this is still a 5 V divider
  //   between two 1k resistors: v(out) = 2.5 V.
  const DcSolution s = solve(
      "Divider with a bypass cap\n"
      "V1 in 0 5\n"
      "R1 in out 1k\n"
      "C1 out 0 1u\n"
      "R2 out 0 1k\n");

  CHECK_NEAR(s.voltage("out"), 2.5, 1e-12);
}

TEST(Dc, FloatingNodeIsReportedAsSingular) {
  //   'out' is connected to the rest of the circuit only through a capacitor,
  //   which is an open at DC. Its KCL row is all zeros, so the matrix is
  //   singular. Real SPICE prints "no DC path to ground"; we throw.
  const Circuit circuit = parseNetlistString(
      "Floating node\n"
      "V1 in 0 5\n"
      "R1 in mid 1k\n"
      "C1 mid out 1u\n"
      "R2 mid 0 1k\n");

  CHECK_THROWS_AS(solveOperatingPoint(circuit), SingularMatrixError);
}

TEST(Dc, ShortedVoltageSourcesAreReportedAsSingular) {
  //   Two sources across the same node pair over-determine the system.
  const Circuit circuit = parseNetlistString(
      "Conflicting sources\n"
      "V1 a 0 5\n"
      "V2 a 0 3\n"
      "R1 a 0 1k\n");

  CHECK_THROWS_AS(solveOperatingPoint(circuit), SingularMatrixError);
}

TEST(Dc, UnknownNodeLookupThrows) {
  const DcSolution s = solve("Lookup\nV1 a 0 5\nR1 a 0 1k\n");
  CHECK_THROWS_AS(s.voltage("nonexistent"), std::out_of_range);
  CHECK_THROWS_AS(s.current("R1"), std::out_of_range);
}

TEST(Dc, KirchhoffCurrentLawHoldsAtEveryNode) {
  //   A property-based check rather than a hand-computed one: whatever the
  //   solver returns, substituting it back into the assembled system must
  //   reproduce the right-hand side. This is the test that keeps catching bugs
  //   long after the hand-worked cases stop.
  const Circuit circuit = parseNetlistString(
      "KCL residual\n"
      "V1 1 0 DC 9\n"
      "R1 1 2 4.7k\n"
      "R2 2 0 10k\n"
      "R3 2 3 2.2k\n"
      "R4 3 0 3.3k\n"
      "I1 0 3 250u\n");

  const DcSolution s = solveOperatingPoint(circuit);
  const minispice::MnaSystem system = circuit.buildSystem();
  const std::vector<double> residual = system.matrix().multiply(s.raw());

  for (std::size_t i = 0; i < residual.size(); ++i) {
    CHECK_NEAR(residual[i] - system.rhs()[i], 0.0, 1e-12);
  }
}

TEST(Dc, ScalesToALongLadder) {
  //   200 identical 1k resistors in series from a 200 V source. Node k sits at
  //   200 - k volts, exactly. A closed-form answer for a system large enough
  //   that an indexing bug would show up.
  std::string netlist = "Long ladder\nV1 n0 0 DC 200\n";
  const int stages = 200;
  for (int k = 0; k < stages; ++k) {
    netlist += "R" + std::to_string(k) + " n" + std::to_string(k) + " n" +
               std::to_string(k + 1) + " 1k\n";
  }
  netlist += "R" + std::to_string(stages) + " n" + std::to_string(stages) +
             " 0 1meg\n";

  const DcSolution s = solve(netlist);
  //   Total series resistance 200k plus a 1meg terminator: the ladder current
  //   is 200 / 1.2meg, so the drop per 1k stage is 200/1200 = 1/6 V.
  const double perStage = 200.0 / 1200.0;
  CHECK_NEAR(s.voltage("n0"), 200.0, 1e-9);
  CHECK_NEAR(s.voltage("n100"), 200.0 - 100.0 * perStage, 1e-8);
  CHECK_NEAR(s.voltage("n200"), 200.0 - 200.0 * perStage, 1e-8);
}
