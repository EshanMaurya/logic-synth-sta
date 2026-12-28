#!/bin/sh
# Checks that a mapped netlist is equivalent to a reference module.
# usage: yosys_check.sh <cells.v> <mapped.v> <reference.v> <mapped_module> <reference_module>
# Set YOSYS to use a different yosys command.
if [ "$#" -ne 5 ]; then
  echo "usage: $0 <cells.v> <mapped.v> <reference.v> <mapped_module> <reference_module>" >&2
  exit 2
fi
YOSYS=${YOSYS:-yosys}
$YOSYS -q -p "read_verilog $1; read_verilog $2; read_verilog $3; proc; miter -equiv -flatten -make_assert $4 $5 miter; sat -verify -prove-asserts -show-ports miter"
status=$?
if [ $status -eq 0 ]; then echo "EQUIVALENT: $4 == $5"; else echo "NOT EQUIVALENT (or error): $4 vs $5" >&2; fi
exit $status