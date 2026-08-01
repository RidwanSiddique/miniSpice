# The simulator itself lives in a static library so that both the command-line
# tool and the test binaries can link against exactly the same code. Only
# main.cpp is excluded - a library must not contain a main().
add_library(minispice_core STATIC
  Matrix.cpp
  LinearSolver.cpp
  MnaSystem.cpp
  NodeMap.cpp
  Circuit.cpp
  Parser.cpp
  DcAnalysis.cpp
  devices/Resistor.cpp
  devices/Capacitor.cpp
  devices/VoltageSource.cpp
  devices/CurrentSource.cpp
)

# PUBLIC means: this include directory is needed to *build* minispice_core, and
# is also needed by anything that links against it. PRIVATE would keep it to
# ourselves; INTERFACE would mean we do not need it but our users do.
target_include_directories(minispice_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/../include)

# Warnings are PRIVATE: we want them on our own code, but we do not want to
# force them onto anyone who links our library.
target_link_libraries(minispice_core PRIVATE minispice_warnings)

# The command-line front end.
add_executable(minispice main.cpp)
target_link_libraries(minispice PRIVATE minispice_core minispice_warnings)
