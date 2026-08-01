/// \file Types.h
/// \brief Small vocabulary types shared across the simulator.
#pragma once

#include <cstddef>
#include <limits>

namespace minispice {

/// Index of a circuit node.
///
/// Nodes are numbered 0..N-1 and map directly onto the first N rows of the MNA
/// matrix. Ground is not an unknown - its voltage is 0 by definition - so it
/// gets a sentinel value instead of a row.
using NodeIndex = std::size_t;

/// The sentinel meaning "this terminal is tied to ground".
///
/// Every stamp must check for it. Writing to a ground row would add the
/// redundant KCL equation that makes the system singular; MnaSystem does that
/// check in one place so individual devices do not have to.
inline constexpr NodeIndex kGroundNode = std::numeric_limits<NodeIndex>::max();
// `inline constexpr` at namespace scope gives every translation unit the same
// object with no ODR violation. Before C++17 this needed an extern declaration
// plus a definition in exactly one .cpp file.

/// Index of an extra MNA unknown (a branch current). Voltage sources introduce
/// one each; inductors will too, in Layer 2.
using BranchIndex = std::size_t;

}  // namespace minispice
