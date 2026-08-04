#include "minispice/Parser.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <vector>

#include "minispice/StringUtil.h"
#include "minispice/devices/Capacitor.h"
#include "minispice/devices/CurrentSource.h"
#include "minispice/devices/Resistor.h"
#include "minispice/devices/VoltageSource.h"

namespace minispice {
namespace {

/// Splits a line on whitespace. Returns an empty vector for a blank line.
std::vector<std::string> tokenize(const std::string& line) {
  std::vector<std::string> tokens;
  std::istringstream stream(line);
  std::string token;
  while (stream >> token) {   // operator>> on a stream skips whitespace for us
    tokens.push_back(token);
  }
  return tokens;
}

/// Strips an inline comment introduced by ';' or by '$ '.
std::string stripInlineComment(const std::string& line) {
  const std::size_t pos = line.find(';');
  if (pos == std::string::npos) {
    return line;
  }
  return line.substr(0, pos);
}

/// A physical line paired with the line number it came from, after comment
/// stripping and '+' continuation joining.
struct LogicalLine {
  std::size_t number = 0;
  std::string text;
};

/// Reads the stream and produces logical lines: comments removed, continuation
/// lines merged into their parent, blanks dropped.
///
/// Doing this as a separate pass keeps the device parsing below free of
/// lookahead. Splitting lexing from parsing is worth the extra pass every time.
std::vector<LogicalLine> readLogicalLines(std::istream& input,
                                          std::string& titleOut) {
  std::vector<LogicalLine> lines;
  std::string raw;
  std::size_t number = 0;
  bool firstLine = true;

  while (std::getline(input, raw)) {
    ++number;

    // Tolerate CRLF files written on Windows.
    if (!raw.empty() && raw.back() == '\r') {
      raw.pop_back();
    }

    // By SPICE tradition the very first line of a netlist is its title,
    // whatever it contains.
    if (firstLine) {
      firstLine = false;
      titleOut = raw;
      continue;
    }

    if (!raw.empty() && raw[0] == '*') {
      continue;   // whole-line comment
    }

    std::string text = stripInlineComment(raw);
    const std::size_t firstNonSpace = text.find_first_not_of(" \t");
    if (firstNonSpace == std::string::npos) {
      continue;   // blank
    }

    if (text[firstNonSpace] == '+') {
      if (lines.empty()) {
        throw ParseError(number, "continuation line '+' with nothing to continue");
      }
      lines.back().text += " " + text.substr(firstNonSpace + 1);
      continue;
    }

    lines.push_back(LogicalLine{number, text});
  }
  return lines;
}

/// Parses "DC 5", "5", or "DC=5" style value fields following the two nodes.
double parseSourceValue(const std::vector<std::string>& tokens,
                        std::size_t line) {
  // tokens[0]=name, [1]=n+, [2]=n-, then either "value" or "DC value".
  if (tokens.size() < 4) {
    throw ParseError(line, "source '" + tokens[0] +
                               "' needs two nodes and a value");
  }
  const std::string third = toLowerCopy(tokens[3]);
  if (third == "dc") {
    if (tokens.size() < 5) {
      throw ParseError(line, "source '" + tokens[0] + "' has DC but no value");
    }
    return parseSpiceValue(tokens[4], line);
  }
  if (third.rfind("dc=", 0) == 0) {   // rfind(s, 0) == 0 is "starts with"
    return parseSpiceValue(tokens[3].substr(3), line);
  }
  return parseSpiceValue(tokens[3], line);
}

void requireTokenCount(const std::vector<std::string>& tokens, std::size_t n,
                       std::size_t line, const std::string& usage) {
  if (tokens.size() < n) {
    throw ParseError(line, "malformed element '" + tokens[0] +
                               "'; expected: " + usage);
  }
}

}  // namespace

ParseError::ParseError(std::size_t line, const std::string& message)
    : std::runtime_error("line " + std::to_string(line) + ": " + message),
      line_(line) {}

double parseSpiceValue(const std::string& token, std::size_t line) {
  if (token.empty()) {
    throw ParseError(line, "expected a numeric value, got an empty token");
  }

  // std::strtod parses the longest valid numeric prefix and reports, via `end`,
  // where it stopped. That is exactly the behaviour we want: the leftover tail
  // is the engineering suffix.
  errno = 0;
  const char* begin = token.c_str();
  char* end = nullptr;
  const double mantissa = std::strtod(begin, &end);

  if (end == begin) {
    throw ParseError(line, "'" + token + "' is not a number");
  }
  if (errno == ERANGE) {
    throw ParseError(line, "'" + token + "' is out of range for a double");
  }

  const std::string suffix = toLowerCopy(std::string(end));
  if (suffix.empty()) {
    return mantissa;
  }

  // Order matters: "meg" and "mil" must be tested before the bare "m", or
  // "1meg" would be read as 1 milli followed by junk.
  struct SuffixEntry {
    const char* text;
    double multiplier;
  };
  static const SuffixEntry kSuffixes[] = {
      {"meg", 1e6},  {"mil", 25.4e-6}, {"t", 1e12}, {"g", 1e9},
      {"k", 1e3},    {"m", 1e-3},      {"u", 1e-6}, {"n", 1e-9},
      {"p", 1e-12},  {"f", 1e-15},
  };

  for (const SuffixEntry& entry : kSuffixes) {
    const std::string text(entry.text);
    if (suffix.rfind(text, 0) == 0) {
      return mantissa * entry.multiplier;
    }
  }

  // Anything else is a unit spelling such as "ohm" or "v"; SPICE ignores it.
  return mantissa;
}

Circuit parseNetlist(std::istream& input, const std::string& sourceName) {
  Circuit circuit;
  std::string title;
  const std::vector<LogicalLine> lines = readLogicalLines(input, title);
  circuit.setTitle(title.empty() ? sourceName : title);

  bool sawEnd = false;

  for (const LogicalLine& logical : lines) {
    if (sawEnd) {
      break;   // everything after .end is ignored, as in real SPICE
    }

    const std::vector<std::string> tokens = tokenize(logical.text);
    if (tokens.empty()) {
      continue;
    }
    const std::size_t line = logical.number;
    const std::string& head = tokens[0];

    // ---- Directives ------------------------------------------------------
    if (head[0] == '.') {
      const std::string directive = toLowerCopy(head);
      if (directive == ".end") {
        sawEnd = true;
      } else if (directive == ".op" || directive == ".options" ||
                 directive == ".title") {
        // .op is the only analysis Layer 1 performs and it is the default, so
        // seeing it is a no-op. .options and .title are accepted and ignored.
      } else {
        throw ParseError(line, "unsupported directive '" + head +
                                   "'; Layer 1 supports .op, .options, .title "
                                   "and .end");
      }
      continue;
    }

    // ---- Elements --------------------------------------------------------
    // SPICE dispatches on the first letter of the instance name. This is the
    // one place in the codebase that has to know about every device type; the
    // factory table is the seam where Layer 2 adds D and M.
    const char kind = static_cast<char>(std::tolower(static_cast<unsigned char>(head[0])));
    NodeMap& nodes = circuit.nodes();

    switch (kind) {
      case 'r': {
        requireTokenCount(tokens, 4, line, "Rname n+ n- value");
        const NodeIndex np = nodes.intern(tokens[1]);
        const NodeIndex nm = nodes.intern(tokens[2]);
        const double value = parseSpiceValue(tokens[3], line);
        circuit.addDevice(std::make_unique<Resistor>(toLowerCopy(head), np, nm, value));
        break;
      }
      case 'c': {
        requireTokenCount(tokens, 4, line, "Cname n+ n- value");
        const NodeIndex np = nodes.intern(tokens[1]);
        const NodeIndex nm = nodes.intern(tokens[2]);
        const double value = parseSpiceValue(tokens[3], line);
        circuit.addDevice(std::make_unique<Capacitor>(toLowerCopy(head), np, nm, value));
        break;
      }
      case 'v': {
        requireTokenCount(tokens, 4, line, "Vname n+ n- [DC] value");
        const NodeIndex np = nodes.intern(tokens[1]);
        const NodeIndex nm = nodes.intern(tokens[2]);
        const double value = parseSourceValue(tokens, line);
        circuit.addDevice(std::make_unique<VoltageSource>(toLowerCopy(head), np, nm, value));
        break;
      }
      case 'i': {
        requireTokenCount(tokens, 4, line, "Iname n+ n- [DC] value");
        const NodeIndex np = nodes.intern(tokens[1]);
        const NodeIndex nm = nodes.intern(tokens[2]);
        const double value = parseSourceValue(tokens, line);
        circuit.addDevice(std::make_unique<CurrentSource>(toLowerCopy(head), np, nm, value));
        break;
      }
      default:
        throw ParseError(line, "unknown element type '" +
                                   std::string(1, head[0]) + "' in '" + head +
                                   "'; Layer 1 supports R, C, V and I");
    }
  }

  if (circuit.deviceCount() == 0) {
    throw ParseError(0, "netlist '" + sourceName + "' contains no devices");
  }
  return circuit;
  // Circuit is move-only, and returning a local by value is a move (or is
  // elided entirely). No copy of the device list happens here.
}

Circuit parseNetlistString(const std::string& text,
                           const std::string& sourceName) {
  std::istringstream stream(text);
  return parseNetlist(stream, sourceName);
}

Circuit parseNetlistFile(const std::string& path) {
  std::ifstream file(path);
  if (!file) {
    throw std::runtime_error("cannot open netlist file '" + path + "'");
  }
  return parseNetlist(file, path);
  // `file` closes itself when it goes out of scope, including on the exception
  // path. That is RAII again: no explicit close(), no way to forget it.
}

}  // namespace minispice
