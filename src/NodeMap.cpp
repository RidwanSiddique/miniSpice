#include "minispice/NodeMap.h"

#include "minispice/StringUtil.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace minispice {

bool NodeMap::isGroundName(const std::string& name) {
  const std::string lowered = toLowerCopy(name);
  return lowered == "0" || lowered == "gnd" || lowered == "ground";
}

NodeIndex NodeMap::intern(const std::string& name) {
  if (isGroundName(name)) {
    return kGroundNode;
  }
  const std::string key = toLowerCopy(name);

  // find() returns an iterator; comparing against end() is how you ask "was it
  // there?". This is one lookup. Calling count() and then operator[] would hash
  // the string twice.
  const auto it = indices_.find(key);
  if (it != indices_.end()) {
    return it->second;
  }

  const NodeIndex index = names_.size();
  names_.push_back(key);
  indices_.emplace(key, index);
  return index;
}

NodeIndex NodeMap::lookup(const std::string& name) const {
  if (isGroundName(name)) {
    return kGroundNode;
  }
  const auto it = indices_.find(toLowerCopy(name));
  if (it == indices_.end()) {
    throw std::out_of_range("unknown node '" + name + "'");
  }
  return it->second;
}

const std::string& NodeMap::nameOf(NodeIndex index) const {
  if (index >= names_.size()) {
    throw std::out_of_range("NodeMap::nameOf: index out of range");
  }
  return names_[index];
}

}  // namespace minispice
