Floating node - this netlist is meant to fail
* Node 'out' reaches the circuit only through C1, which is an open at DC.
* Its KCL row is therefore all zeros and the matrix is singular. MiniSPICE
* should say so clearly rather than print nonsense.
V1 in  0   DC 5
R1 in  mid 1k
R2 mid 0   1k
C1 mid out 1u
.end
