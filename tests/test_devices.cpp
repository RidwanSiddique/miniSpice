/// \file test_devices.cpp
/// \brief Unit tests for individual device stamps.
///
/// These check the matrix entries directly rather than going through a solve.
/// When a circuit answer is wrong, a failing stamp test tells you which device
/// is at fault; a failing circuit test only tells you that something is.
#include <memory>
#include <stdexcept>

#include "TestFramework.h"
#include "minispice/Circuit.h"
#include "minispice/MnaSystem.h"
#include "minispice/devices/Capacitor.h"
#include "minispice/devices/CurrentSource.h"
#include "minispice/devices/Resistor.h"
#include "minispice/devices/VoltageSource.h"

using namespace minispice;

TEST(Resistor, StampsTheFourElementPattern) {
  MnaSystem system(2, 0);
  const Resistor r("R1", 0, 1, 1000.0);
  r.stamp(system);

  const Matrix& a = system.matrix();
  CHECK_NEAR(a(0, 0),  1e-3, 1e-15);
  CHECK_NEAR(a(1, 1),  1e-3, 1e-15);
  CHECK_NEAR(a(0, 1), -1e-3, 1e-15);
  CHECK_NEAR(a(1, 0), -1e-3, 1e-15);
}

TEST(Resistor, GroundedTerminalOnlyStampsTheDiagonal) {
  MnaSystem system(1, 0);
  const Resistor r("R1", 0, kGroundNode, 500.0);
  r.stamp(system);
  CHECK_NEAR(system.matrix()(0, 0), 2e-3, 1e-15);
}

TEST(Resistor, RejectsNonPositiveResistance) {
  CHECK_THROWS_AS(Resistor("R1", 0, 1, 0.0), std::invalid_argument);
  CHECK_THROWS_AS(Resistor("R2", 0, 1, -100.0), std::invalid_argument);
}

TEST(Resistor, ParallelResistorsAddConductance) {
  MnaSystem system(1, 0);
  Resistor("R1", 0, kGroundNode, 1000.0).stamp(system);
  Resistor("R2", 0, kGroundNode, 1000.0).stamp(system);
  // Stamps accumulate; they never overwrite. Two 1k resistors in parallel are
  // 2 mS, i.e. 500 ohms.
  CHECK_NEAR(system.matrix()(0, 0), 2e-3, 1e-15);
}

TEST(Capacitor, IsAnOpenCircuitAtDc) {
  MnaSystem system(2, 0);
  const Capacitor c("C1", 0, 1, 1e-6);
  c.stamp(system);

  const Matrix& a = system.matrix();
  for (std::size_t r = 0; r < a.rows(); ++r) {
    for (std::size_t col = 0; col < a.cols(); ++col) {
      CHECK_NEAR(a(r, col), 0.0, 0.0);
    }
  }
}

TEST(Capacitor, RejectsNonPositiveCapacitance) {
  CHECK_THROWS_AS(Capacitor("C1", 0, 1, 0.0), std::invalid_argument);
}

TEST(VoltageSource, StampsIncidenceAndConstraint) {
  MnaSystem system(2, 1);
  VoltageSource v("V1", 0, 1, 5.0);
  v.assignBranch(0);
  v.stamp(system);

  const Matrix& a = system.matrix();
  const std::size_t k = system.branchRow(0);   // row 2

  CHECK_NEAR(a(0, k),  1.0, 0.0);   // current leaves n+
  CHECK_NEAR(a(1, k), -1.0, 0.0);   // and enters n-
  CHECK_NEAR(a(k, 0),  1.0, 0.0);   // constraint: v(n+) - v(n-) = V
  CHECK_NEAR(a(k, 1), -1.0, 0.0);
  CHECK_NEAR(a(k, k),  0.0, 0.0);   // the structural zero that forces pivoting
  CHECK_NEAR(system.rhs()[k], 5.0, 0.0);
}

TEST(VoltageSource, RequestsOneExtraUnknown) {
  const VoltageSource v("V1", 0, 1, 5.0);
  CHECK_EQ(v.extraUnknownCount(), std::size_t{1});
}

TEST(CurrentSource, PushesCurrentIntoTheMinusNode) {
  // I1 0 a 1m: current enters the source at ground and leaves at 'a', so node
  // 'a' receives +1 mA.
  MnaSystem system(1, 0);
  const CurrentSource i("I1", kGroundNode, 0, 1e-3);
  i.stamp(system);
  CHECK_NEAR(system.rhs()[0], 1e-3, 1e-18);
}

TEST(CurrentSource, DrawsCurrentFromThePlusNode) {
  MnaSystem system(1, 0);
  const CurrentSource i("I1", 0, kGroundNode, 1e-3);
  i.stamp(system);
  CHECK_NEAR(system.rhs()[0], -1e-3, 1e-18);
}

TEST(Device, PolymorphicDispatchThroughBasePointer) {
  // The property the whole design rests on: the caller holds a Device* and does
  // not know or care which concrete class it points at.
  std::vector<std::unique_ptr<Device>> devices;
  devices.push_back(std::make_unique<Resistor>("R1", 0, kGroundNode, 1000.0));
  devices.push_back(std::make_unique<Capacitor>("C1", 0, kGroundNode, 1e-9));

  MnaSystem system(1, 0);
  for (const std::unique_ptr<Device>& device : devices) {
    device->stamp(system);
  }

  CHECK_EQ(devices[0]->typeName(), std::string("R"));
  CHECK_EQ(devices[1]->typeName(), std::string("C"));
  CHECK_NEAR(system.matrix()(0, 0), 1e-3, 1e-15);   // only the resistor stamped
}

TEST(Circuit, AssignsBranchIndicesInNetlistOrder) {
  Circuit circuit;
  auto v1 = std::make_unique<VoltageSource>("V1", 0, kGroundNode, 1.0);
  auto v2 = std::make_unique<VoltageSource>("V2", 1, kGroundNode, 2.0);
  const VoltageSource* v1Raw = v1.get();
  const VoltageSource* v2Raw = v2.get();

  circuit.addDevice(std::move(v1));
  circuit.addDevice(std::move(v2));

  CHECK_EQ(v1Raw->branch(), std::size_t{0});
  CHECK_EQ(v2Raw->branch(), std::size_t{1});
  CHECK_EQ(circuit.branchCount(), std::size_t{2});
}

TEST(Circuit, RejectsNullDevice) {
  Circuit circuit;
  CHECK_THROWS_AS(circuit.addDevice(nullptr), std::invalid_argument);
}

TEST(MnaSystem, IgnoresWritesInvolvingGround) {
  MnaSystem system(1, 0);
  system.addToMatrix(kGroundNode, 0, 99.0);
  system.addToMatrix(0, kGroundNode, 99.0);
  system.addToRhs(kGroundNode, 99.0);
  CHECK_NEAR(system.matrix()(0, 0), 0.0, 0.0);
  CHECK_NEAR(system.rhs()[0], 0.0, 0.0);
}

TEST(MnaSystem, ResetKeepsDimensionsAndClearsValues) {
  MnaSystem system(2, 1);
  Resistor("R1", 0, 1, 1000.0).stamp(system);
  system.reset();
  CHECK_EQ(system.size(), std::size_t{3});
  CHECK_NEAR(system.matrix()(0, 0), 0.0, 0.0);
}
