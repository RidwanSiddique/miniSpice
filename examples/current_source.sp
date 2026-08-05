Current source driving parallel resistors
* SPICE convention: current flows into n+, through the source, out of n-.
* So "I1 0 a 3m" injects 3 mA into node a.
* Geq = 1/1k + 1/2k = 1.5 mS  ->  v(a) = 3m / 1.5m = 2 V
I1 0 a DC 3m
R1 a 0 1k
R2 a 0 2k
.end
