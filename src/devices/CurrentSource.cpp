#include "minispice/devices/CurrentSource.h"

#include <utility>

namespace minispice {

CurrentSource::CurrentSource(std::string name, NodeIndex nodePlus,
                             NodeIndex nodeMinus, double amps)
    : TwoTerminalDevice(std::move(name), nodePlus, nodeMinus), current_(amps) {}

void CurrentSource::stamp(MnaSystem& system) const {
  system.addCurrent(nodePlus(), nodeMinus(), current_);
}

}  // namespace minispice
