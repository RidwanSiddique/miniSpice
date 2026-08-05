/// \file test_parser.cpp
/// \brief Unit tests for SPICE value parsing and netlist parsing.
#include <stdexcept>

#include "TestFramework.h"
#include "minispice/Parser.h"

using minispice::Circuit;
using minispice::ParseError;
using minispice::parseNetlistString;
using minispice::parseSpiceValue;

TEST(Value, ParsesPlainNumbers) {
  CHECK_NEAR(parseSpiceValue("100"), 100.0, 1e-12);
  CHECK_NEAR(parseSpiceValue("-2.5"), -2.5, 1e-12);
  CHECK_NEAR(parseSpiceValue("1e4"), 1e4, 1e-6);
  CHECK_NEAR(parseSpiceValue("2.5e-3"), 2.5e-3, 1e-15);
}

TEST(Value, ParsesEngineeringSuffixes) {
  CHECK_NEAR(parseSpiceValue("1k"), 1e3, 1e-9);
  CHECK_NEAR(parseSpiceValue("2.2K"), 2.2e3, 1e-9);
  CHECK_NEAR(parseSpiceValue("1g"), 1e9, 1e-3);
  CHECK_NEAR(parseSpiceValue("1t"), 1e12, 1.0);
  CHECK_NEAR(parseSpiceValue("1u"), 1e-6, 1e-18);
  CHECK_NEAR(parseSpiceValue("10n"), 10e-9, 1e-18);
  CHECK_NEAR(parseSpiceValue("5p"), 5e-12, 1e-20);
  CHECK_NEAR(parseSpiceValue("3f"), 3e-15, 1e-24);
}

TEST(Value, DistinguishesMegaFromMilli) {
  // The single most common SPICE gotcha: M is milli, MEG is mega.
  CHECK_NEAR(parseSpiceValue("1meg"), 1e6, 1e-3);
  CHECK_NEAR(parseSpiceValue("1MEG"), 1e6, 1e-3);
  CHECK_NEAR(parseSpiceValue("1m"), 1e-3, 1e-15);
  CHECK_NEAR(parseSpiceValue("1M"), 1e-3, 1e-15);
  CHECK_NEAR(parseSpiceValue("1mil"), 25.4e-6, 1e-15);
}

TEST(Value, IgnoresTrailingUnits) {
  CHECK_NEAR(parseSpiceValue("10kOhm"), 10e3, 1e-9);
  CHECK_NEAR(parseSpiceValue("4.7uF"), 4.7e-6, 1e-15);
  CHECK_NEAR(parseSpiceValue("5V"), 5.0, 1e-12);
}

TEST(Value, RejectsNonNumbers) {
  CHECK_THROWS_AS(parseSpiceValue("abc"), ParseError);
  CHECK_THROWS_AS(parseSpiceValue(""), ParseError);
}

TEST(Netlist, ParsesASimpleCircuit) {
  const Circuit circuit = parseNetlistString(
      "Divider test\n"
      "V1 in 0 DC 10\n"
      "R1 in mid 1k\n"
      "R2 mid 0 1k\n"
      ".op\n"
      ".end\n");

  CHECK_EQ(circuit.deviceCount(), std::size_t{3});
  CHECK_EQ(circuit.nodeCount(), std::size_t{2});     // in, mid; ground excluded
  CHECK_EQ(circuit.branchCount(), std::size_t{1});   // one voltage source
  CHECK_EQ(circuit.systemSize(), std::size_t{3});
  CHECK_EQ(circuit.title(), std::string("Divider test"));
}

TEST(Netlist, TreatsFirstLineAsTitle) {
  // The first line of a SPICE deck is the title even when it looks like an
  // element. Getting this wrong silently drops a device, so it gets a test.
  const Circuit circuit = parseNetlistString(
      "R0 this line is the title\n"
      "V1 a 0 1\n"
      "R1 a 0 1k\n");
  CHECK_EQ(circuit.deviceCount(), std::size_t{2});
}

TEST(Netlist, IsCaseInsensitive) {
  const Circuit circuit = parseNetlistString(
      "case test\n"
      "v1 IN 0 dc 5\n"
      "r1 In OUT 1K\n"
      "R2 out 0 1k\n");
  CHECK_EQ(circuit.nodeCount(), std::size_t{2});   // IN and In are one node
}

TEST(Netlist, RecognisesGroundAliases) {
  const Circuit circuit = parseNetlistString(
      "ground aliases\n"
      "V1 a 0 5\n"
      "R1 a gnd 1k\n"
      "R2 a GROUND 1k\n");
  CHECK_EQ(circuit.nodeCount(), std::size_t{1});   // only 'a' is a real node
}

TEST(Netlist, SkipsCommentsAndBlankLines) {
  const Circuit circuit = parseNetlistString(
      "comments\n"
      "* a full-line comment\n"
      "\n"
      "V1 a 0 5   ; an inline comment\n"
      "R1 a 0 1k\n"
      "* trailing comment\n");
  CHECK_EQ(circuit.deviceCount(), std::size_t{2});
}

TEST(Netlist, JoinsContinuationLines) {
  const Circuit circuit = parseNetlistString(
      "continuations\n"
      "V1 a 0\n"
      "+ DC 5\n"
      "R1 a 0\n"
      "+ 2k\n");
  CHECK_EQ(circuit.deviceCount(), std::size_t{2});
}

TEST(Netlist, StopsAtEndDirective) {
  const Circuit circuit = parseNetlistString(
      "early end\n"
      "V1 a 0 5\n"
      "R1 a 0 1k\n"
      ".end\n"
      "R2 a 0 1k\n");
  CHECK_EQ(circuit.deviceCount(), std::size_t{2});
}

TEST(Netlist, RejectsUnknownElement) {
  CHECK_THROWS_AS(parseNetlistString("bad\nQ1 a b c 1k\n"), ParseError);
}

TEST(Netlist, RejectsUnknownDirective) {
  CHECK_THROWS_AS(parseNetlistString("bad\nR1 a 0 1k\n.tran 1n 10n\n"),
                  ParseError);
}

TEST(Netlist, RejectsTruncatedElement) {
  CHECK_THROWS_AS(parseNetlistString("bad\nR1 a 0\n"), ParseError);
}

TEST(Netlist, RejectsOrphanContinuation) {
  CHECK_THROWS_AS(parseNetlistString("bad\n+ 1k\n"), ParseError);
}

TEST(Netlist, RejectsEmptyCircuit) {
  CHECK_THROWS_AS(parseNetlistString("title only\n* nothing here\n"),
                  ParseError);
}

TEST(Netlist, RejectsNonPositiveResistance) {
  CHECK_THROWS_AS(parseNetlistString("bad\nV1 a 0 5\nR1 a 0 0\n"),
                  std::invalid_argument);
}

TEST(Netlist, ReportsTheLineNumber) {
  bool caught = false;
  try {
    parseNetlistString(
        "line numbers\n"
        "V1 a 0 5\n"
        "R1 a 0 1k\n"
        "X9 a 0 1k\n");
  } catch (const ParseError& e) {
    caught = true;
    CHECK_EQ(e.line(), std::size_t{4});
  }
  CHECK(caught);
}
