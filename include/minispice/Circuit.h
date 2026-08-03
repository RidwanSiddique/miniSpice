/// \file Circuit.h
/// \brief Owns the parsed devices and knows how to assemble the MNA system.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "minispice/Device.h"
#include "minispice/MnaSystem.h"
#include "minispice/NodeMap.h"

namespace minispice {

/// A parsed circuit: a node map plus a list of devices.
///
/// ## Ownership
///
/// Devices are held as `std::unique_ptr<Device>`. Two things follow.
///
/// First, we need pointers rather than values because the vector holds objects
/// of different concrete types, and polymorphism only works through a pointer
/// or reference. Storing `std::vector<Device>` would slice every device down to
/// its base part.
///
/// Second, unique_ptr means the Circuit owns them and destroys them when it
/// dies - no delete anywhere in the codebase, no leak possible, exception-safe
/// by construction. That is RAII, and it is the single most important idea in
/// modern C++.
///
/// A consequence: unique_ptr is move-only, so Circuit is move-only too. You can
/// return a Circuit from a function and pass it around, but you cannot
/// accidentally copy one. Layer 4 will want deliberate copies for per-thread
/// device parameter perturbation, and it will get them via an explicit clone().
class Circuit {
public:
  Circuit() = default;

  // Move-only, mirroring the unique_ptr members. Spelling these out rather than
  // letting them be implicit documents the intent and stops the copy operations
  // being silently suppressed in a way that confuses readers later.
  Circuit(const Circuit&) = delete;
  Circuit& operator=(const Circuit&) = delete;
  Circuit(Circuit&&) noexcept = default;
  Circuit& operator=(Circuit&&) noexcept = default;
  ~Circuit() = default;

  /// Takes ownership of a device and assigns it any branch unknowns it needs.
  ///
  /// The parameter is by value: callers must std::move a unique_ptr in, which
  /// makes the transfer of ownership visible at every call site.
  void addDevice(std::unique_ptr<Device> device);

  /// The node name table. Non-const so the parser can intern new names.
  NodeMap& nodes() noexcept { return nodes_; }
  const NodeMap& nodes() const noexcept { return nodes_; }

  const std::vector<std::unique_ptr<Device>>& devices() const noexcept {
    return devices_;
  }

  std::size_t deviceCount() const noexcept { return devices_.size(); }
  std::size_t nodeCount() const noexcept { return nodes_.size(); }
  std::size_t branchCount() const noexcept { return branchCount_; }

  /// Size of the MNA system this circuit produces.
  std::size_t systemSize() const noexcept { return nodeCount() + branchCount_; }

  /// Allocates a zeroed system and stamps every device into it.
  MnaSystem buildSystem() const;

  /// Stamps into an existing system without reallocating. Layer 2 calls this
  /// once per Newton iteration after MnaSystem::reset().
  void stampInto(MnaSystem& system) const;

  /// Optional title line from the netlist.
  const std::string& title() const noexcept { return title_; }
  void setTitle(std::string title) { title_ = std::move(title); }

private:
  NodeMap nodes_;
  std::vector<std::unique_ptr<Device>> devices_;
  std::size_t branchCount_ = 0;
  std::string title_;
};

}  // namespace minispice
