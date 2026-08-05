Biased RC node
* The capacitor is an open circuit at DC, so it changes nothing here.
* It is present so that the same netlist runs unchanged under the transient
* analysis added in Layer 2.
*
* v(out) = 5 * 10k/(10k+10k) = 2.5 V
V1 in  0   DC 5
R1 in  out 10k
R2 out 0   10k
C1 out 0   1u
.op
.end
