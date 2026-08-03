/// \file Device.h
/// \brief The abstract base class every circuit element derives from.
#pragma once

#include <string>

#include "minispice/MnaSystem.h"
#include "minispice/Types.h"

namespace minispice {

/// Interface implemented by every circuit element.
///
/// The design contract: a Device knows how to add its own contribution to the
/// MNA system and nothing else. It does not know how the matrix is stored, how
/// it is solved, or what other devices exist. That is what lets the analysis
/// code loop over `std::vector<std::unique_ptr<Device>>` and call stamp() on
/// each one without a single `if (type == RESISTOR)` branch anywhere.
///
/// Adding an inductor in Layer 2 means writing one new class. It means editing
/// zero existing files apart from the parser's device table. That property is
/// the entire point of the open/closed principle, and it is the specific thing
/// an interviewer is checking when they ask you to design a class hierarchy.
class Device {
public:
  /// A base class with virtual functions needs a virtual destructor.
  ///
  /// Without it, `delete` through a `Device*` pointing at a Resistor runs only
  /// ~Device, leaking whatever the derived class owned - undefined behaviour,
  /// and a question you will be asked in an interview. `= default` tells the
  /// compiler to generate the obvious body.
  virtual ~Device() = default;

  /// Adds this device's contribution to the linear system.
  ///
  /// `= 0` makes this a pure virtual function: Device declares it but provides
  /// no body, so Device cannot be instantiated and every concrete subclass must
  /// supply an implementation.
  ///
  /// The method is const because stamping must not mutate the device. That
  /// matters in Layer 4, where several threads stamp the same device list into
  /// their own private matrices concurrently.
  virtual void stamp(MnaSystem& system) const = 0;

  /// How many extra MNA unknowns (branch currents) this device needs.
  /// Voltage sources need one; passive elements need none.
  virtual std::size_t extraUnknownCount() const { return 0; }

  /// Called by Circuit during setup to tell the device which branch row it owns.
  /// The default does nothing, which is correct for devices that asked for none.
  virtual void assignBranch(BranchIndex /*first*/) {}
  // The parameter name is commented out rather than deleted so the signature
  // still documents itself while -Wunused-parameter stays quiet.

  /// SPICE letter/type of this device, for diagnostics: "R", "C", "V", "I".
  virtual std::string typeName() const = 0;

  /// Instance name from the netlist, e.g. "R1".
  const std::string& name() const noexcept { return name_; }

protected:
  /// Protected, not public: only derived classes construct a Device.
  explicit Device(std::string name) : name_(std::move(name)) {}
  // Taking the string by value and moving it is the modern idiom. Callers
  // passing a temporary get a move (no allocation); callers passing an lvalue
  // get one copy. Writing `const std::string&` and then copying would force an
  // allocation in both cases.

  // Copying a polymorphic base is a trap (object slicing), so these are
  // protected rather than public: derived classes can still use them for their
  // own copy constructors, but outside code cannot slice a Device.
  Device(const Device&) = default;
  Device& operator=(const Device&) = default;
  Device(Device&&) = default;
  Device& operator=(Device&&) = default;

private:
  std::string name_;
};

/// Common base for elements with exactly two terminals, which is all of Layer 1.
///
/// This exists purely to avoid repeating the two node members and their
/// accessors four times. It is still abstract - it does not implement stamp().
class TwoTerminalDevice : public Device {
public:
  NodeIndex nodePlus() const noexcept { return nodePlus_; }
  NodeIndex nodeMinus() const noexcept { return nodeMinus_; }

protected:
  TwoTerminalDevice(std::string name, NodeIndex nodePlus, NodeIndex nodeMinus)
      : Device(std::move(name)), nodePlus_(nodePlus), nodeMinus_(nodeMinus) {}

private:
  NodeIndex nodePlus_;
  NodeIndex nodeMinus_;
};

}  // namespace minispice
