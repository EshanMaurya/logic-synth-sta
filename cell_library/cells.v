// Simulation models for the cells in cell_library/gates.cpp.
// Module names and pin names must match the library exactly.

module NAND2(input A, input B, output Y);
  assign Y = ~(A & B);
endmodule

module INV(input A, output Y);
  assign Y = ~A;
endmodule

module NAND3(input A, input B, input C, output Y);
  assign Y = ~(A & B & C);
endmodule

module NOR2(input A, input B, output Y);
  assign Y = ~(A | B);
endmodule

module AND2(input A, input B, output Y);
  assign Y = A & B;
endmodule

module OR2(input A, input B, output Y);
  assign Y = A | B;
endmodule

module AOI21(input A, input B, input C, output Y);
  assign Y = ~((A & B) | C);
endmodule