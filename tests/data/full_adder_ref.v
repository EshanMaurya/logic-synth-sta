// Behavioral reference for tests/data/full_adder.pla.
module ref_sum(input a, input b, input cin, output sum);
  assign sum = a ^ b ^ cin;
endmodule

module ref_cout(input a, input b, input cin, output cout);
  assign cout = (a & b) | (a & cin) | (b & cin);
endmodule