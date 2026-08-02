/// \file NodeMap.h
/// \brief Translates netlist node names into contiguous matrix indices.
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "minispice/Types.h"

namespace minispice {

/// Maps node names ("in", "out", "n1") to NodeIndex values, and back.
///
/// SPICE treats the names "0", "gnd" and "ground" as the reference node. Those
/// all resolve to kGroundNode and never receive a matrix row.
class NodeMap {
public:
  /// Returns the index for `name`, creating one if this is the first sighting.
  NodeIndex intern(const std::string& name);

  /// Returns the index for `name`, or kGroundNode if it is a ground alias.
  /// Throws std::out_of_range if the node is unknown. Use this for lookups that
  /// must not create nodes, such as a .print directive naming a typo'd node.
  NodeIndex lookup(const std::string& name) const;

  /// True if the name refers to the reference node.
  static bool isGroundName(const std::string& name);

  /// Number of non-ground nodes, i.e. the number of KCL rows in the matrix.
  std::size_t size() const noexcept { return names_.size(); }

  /// Name of a node, in index order. Used when printing results.
  const std::string& nameOf(NodeIndex index) const;

  /// All non-ground node names, in index order.
  const std::vector<std::string>& names() const noexcept { return names_; }

private:
  std::vector<std::string> names_;                        ///< index -> name
  std::unordered_map<std::string, NodeIndex> indices_;    ///< name -> index
  // Two containers holding the same information in opposite directions. The
  // hash map gives O(1) lookup by name during parsing; the vector gives O(1)
  // lookup by index and a stable iteration order when reporting results.
};

}  // namespace minispice
