/// \file Parser.h
/// \brief Reads SPICE-syntax netlists into a Circuit.
///
/// ## Supported syntax (Layer 1)
///
///     * a comment line, or the title if it is the first line
///     R1 in out 10k          ; resistor, inline comment after ';'
///     C1 out 0 1u            ; capacitor (open circuit at DC)
///     V1 in 0 DC 5           ; independent voltage source
///     I1 0 out 1m            ; independent current source
///     + continuation of the previous line
///     .op                    ; DC operating point (the default anyway)
///     .end
///
/// Node names are arbitrary identifiers; "0", "gnd" and "ground" mean the
/// reference node. Everything is case-insensitive.
#pragma once

#include <istream>
#include <stdexcept>
#include <string>

#include "minispice/Circuit.h"

namespace minispice {

/// Thrown for any malformed netlist input. Always carries a line number,
/// because a parse error without one is useless to the person who wrote the
/// file - and "excellent written communication" in a job posting includes the
/// messages your software prints.
class ParseError : public std::runtime_error {
public:
  ParseError(std::size_t line, const std::string& message);

  std::size_t line() const noexcept { return line_; }

private:
  std::size_t line_;
};

/// Converts a SPICE value token to a double.
///
/// Accepts an optional engineering suffix and ignores any trailing unit text,
/// so "10k", "10K", "10kOhm" and "1e4" all give 10000.
///
/// The suffixes are the SPICE standard set:
///
///     T   1e12      MEG 1e6       U   1e-6
///     G   1e9       K   1e3       N   1e-9
///     MIL 25.4e-6   M   1e-3      P   1e-12
///                                 F   1e-15
///
/// Note M vs MEG. In SPICE, `1M` is one milli, not one mega - so `R1 a b 1M` is
/// a one-milliohm resistor. This trips up every newcomer, and getting it right
/// is a small signal that you have actually used the tools.
///
/// \throws ParseError if the token is not a number.
double parseSpiceValue(const std::string& token, std::size_t line = 0);

/// Parses a netlist from a stream. `sourceName` appears in error messages.
Circuit parseNetlist(std::istream& input, const std::string& sourceName = "<stream>");

/// Parses a netlist held in a string. Convenient for tests.
Circuit parseNetlistString(const std::string& text,
                           const std::string& sourceName = "<string>");

/// Parses a netlist file. \throws std::runtime_error if the file cannot be opened.
Circuit parseNetlistFile(const std::string& path);

}  // namespace minispice
