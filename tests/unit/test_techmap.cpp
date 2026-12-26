#include "techmap.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <stdexcept>
#include "decompose.hpp"

struct ExpectedPattern
{
    int Index;
    std::string gateName;
    int num_inputs;
    int root;
};

struct ExpectedMatch
{
    int patternIndex;
    std::vector<int> bindings;
};

struct ExpectedCase
{
    int circuitNode;
    std::vector<ExpectedMatch> matches; // empty implies no match expected
};

struct ExpectedCost
{
    int bestCost;
    int patternIndex;
};

struct ExpectedCell
{
    int patternIndex;
    int outputNode;
    std::vector<int> inputNodes;
};

struct ExpectedLiteral
{
    std::string name;
    Literal::LiteralPolarity polarity;
    int pin;
};

static int dp_cover_test(const SubjectGraph &circuit, const std::vector<pattern> &patterns, const std::vector<ExpectedCost> &expected, const std::string &circuit_name)
{
    int problems = 0;
    std::vector<tmap_result> results = dp_cover(circuit, patterns);

    // Size Check
    if (expected.size() != results.size())
    {
        problems += 1;
        std::cerr << "ERROR: " << circuit_name << " Number of results does not match with number of expected results" << std::endl;
        return problems;
    }
    for (int i = 0; i < static_cast<int>(expected.size()); i++)
    {

        // Cost Check
        if (expected.at(i).bestCost != results.at(i).bestCost)
        {
            problems += 1;
            std::cerr << "ERROR: " << circuit_name << " : At node " << i << " , best cost computed " << results.at(i).bestCost << " does not match expected cost " << expected.at(i).bestCost << std::endl;
        }
        // Pattern Index check
        if (expected.at(i).patternIndex != results.at(i).bestMatch.patternIndex)
        {
            problems += 1;
            std::cerr << "ERROR: " << circuit_name << " : At node " << i << " , patternIndex computed " << results.at(i).bestMatch.patternIndex << " does not match expected patternIndex " << expected.at(i).patternIndex << std::endl;
        }
    }
    return problems;
}

static int extract_test(const std::vector<tmap_result> &resultTable, int root, const std::vector<ExpectedCell> &expectedCells, const std::string &circuit_name)
{
    int problems = 0;
    std::vector<mapped_cell> mappedCell = top_down_extractor(resultTable, root);
    if (mappedCell.size() != expectedCells.size())
    {
        problems += 1;
        std::cerr << "ERROR: " << circuit_name << " : computed size " << mappedCell.size() << " but expected " << expectedCells.size() << std::endl;
        return problems;
    }
    int i = 0;
    for (const mapped_cell &c : mappedCell)
    {
        if (c.patternIndex != expectedCells.at(i).patternIndex)
        {
            problems += 1;
            std::cerr << "ERROR: " << circuit_name << ": " << "cell " << i << " expected pattern index " << expectedCells.at(i).patternIndex << " but got " << c.patternIndex << std::endl;
        }

        if (c.inputNodes != expectedCells.at(i).inputNodes)
        {
            problems += 1;
            std::cerr << "ERROR: " << circuit_name << ": " << "cell " << i << " expected input nodes configuration not matching with computed input nodes " << std::endl;
        }

        if (c.outputNode != expectedCells.at(i).outputNode)
        {
            problems += 1;
            std::cerr << "ERROR: " << circuit_name << ": " << "cell " << i << " expected output node " << expectedCells.at(i).outputNode << " but got " << c.outputNode << std::endl;
        }
        i += 1;
    }
    return problems;
}

static std::vector<lss::Cube> from_string_multiple_strs(const std::vector<std::string> &listofstrs)
{
    std::vector<lss::Cube> result;
    for (const std::string &str : listofstrs)
    {
        result.push_back(lss::Cube::from_string(str));
    }
    return result;
}

int main()
{
    try
    {
        std::vector<ExpectedPattern> expected = {
            {0, "NAND2", 2, 2},
            {1, "INV", 1, 1},
            {2, "NAND3", 3, 5},
            {3, "NOR2", 2, 5},
            {4, "AND2", 2, 3},
            {5, "OR2", 2, 4},
            {6, "AOI21", 3, 6}};

        // ------- TEST FOR build_patterns ------ //
        std::vector<pattern> patterns = build_patterns();
        int problems = 0;
        if (patterns.size() != expected.size())
        {
            problems += 1;
            std::cerr << "ERROR: Patterns vector size found " << patterns.size() << " expected " << expected.size() << std::endl;
            return 1;
        }
        int i = 0;
        for (const pattern &p : patterns)
        {
            if (p.gateIndex != expected.at(i).Index)
            {
                problems += 1;
                std::cerr << "ERROR: Gate Index " << p.gateIndex << " not matching with expected index: " << expected.at(i).Index << std::endl;
            }

            if (p.num_inputs != expected.at(i).num_inputs)
            {
                problems += 1;
                std::cerr << "ERROR: number of inputs " << p.num_inputs << " not matching with expected number of inputs: " << expected.at(i).num_inputs << std::endl;
            }

            if (p.patternGraph.root != expected.at(i).root)
            {
                problems += 1;
                std::cerr << "ERROR: pattern root " << p.patternGraph.root << " not matching with expected root: " << expected.at(i).root << std::endl;
            }

            if (p.patternName != expected.at(i).gateName)
            {
                problems += 1;
                std::cerr << " ERROR: pattern name: " << p.patternName << " not matching with expected name: " << expected.at(i).gateName << std::endl;
            }
            i += 1;
        }

        // ---------- TEST for find_matches ------------- //

        // Sample Circuit
        SubjectGraph circuit;
        circuit.VectorNode = {
            {node::type::PI, {}, 0},        // node 0
            {node::type::PI, {}, 1},        // node 1
            {node::type::NAND, {0, 1}, -1}, // node 2
            {node::type::INV, {2}, -1}      // node 3
        };
        circuit.root = 3;
        // Expected matches table

        std::vector<ExpectedCase> cases = {
            {0, {}},                     // PI: no pattern root is a PI
            {1, {}},                     // PI
            {2, {{0, {0, 1}}}},          // NAND2 only
            {3, {{1, {2}}, {4, {0, 1}}}} // INV, then AND2
        };

        for (ExpectedCase const &c : cases)
        {
            std::vector<match> matches = find_matches(circuit, c.circuitNode, patterns);
            if (matches.size() != c.matches.size())
            { // Checking for size mismatch
                std::cerr << "ERROR: Expected size " << c.matches.size() << " got size " << matches.size() << std::endl;
                problems += 1;
                continue;
            }

            int k = 0;
            for (match const &m : matches)
            {
                if (m.patternIndex != c.matches.at(k).patternIndex)
                {
                    std::cerr << "ERROR: at Circuit node " << c.circuitNode << ", pattern index " << m.patternIndex << " not matching with expected pattern index " << c.matches.at(k).patternIndex << std::endl;
                    problems += 1;
                }

                if (m.bindings != c.matches.at(k).bindings)
                {
                    std::cerr << "ERROR: At Circuit node " << c.circuitNode << " bindings of circuit match not equal to bindings of function " << std::endl;
                    problems += 1;
                }
                k += 1;
            }
        }
        // -------------- TEST FOR dp_cover --------------//
        // Circuit 1: AND2 circuit is the existing `circuit`
        std::vector<ExpectedCost> expected1 = {
            {0, -1}, // node 0: PI
            {0, -1}, // node 1: PI
            {12, 0}, // node 2: NAND2
            {16, 4}  // node 3: AND2 (16) beats INV + NAND2 (20)
        };

        // Circuit 2: AOI21 circuit
        SubjectGraph circuit2;
        circuit2.VectorNode = {
            {node::type::PI, {}, 0},        // node 0
            {node::type::PI, {}, 1},        // node 1
            {node::type::PI, {}, 2},        // node 2
            {node::type::NAND, {0, 1}, -1}, // node 3
            {node::type::INV, {2}, -1},     // node 4
            {node::type::NAND, {4, 3}, -1}, // node 5 (INV input first, NAND second)
            {node::type::INV, {5}, -1}      // node 6
        };
        circuit2.root = 6;

        std::vector<ExpectedCost> expected2 = {
            {0, -1}, // node 0: PI
            {0, -1}, // node 1: PI
            {0, -1}, // node 2: PI
            {12, 0}, // node 3: NAND2
            {8, 1},  // node 4: INV
            {32, 0}, // node 5: NAND2 on {4,3}
            {18, 6}  // node 6: AOI21 on {0,1,2} (needs the crossed order)
        };

        problems += dp_cover_test(circuit, patterns, expected1, "AND2 Circuit");
        problems += dp_cover_test(circuit2, patterns, expected2, "AOI21 Circuit");

        // ------------------- Test for top_down_extractor ------------------//
        // AND2 circuit (root 3)
        std::vector<ExpectedCell> expectedCells1 = {
            {4, 3, {0, 1}} // AND2 drives node 3
        };

        // AOI21 circuit (root 6)
        std::vector<ExpectedCell> expectedCells2 = {
            {6, 6, {0, 1, 2}} // AOI21 drives node 6
        };

        // Third circuit (root 6)
        std::vector<ExpectedCell> expectedCells3 = {
            {2, 5, {0, 1, 2}}, // NAND3 drives node 5 (comes first)
            {1, 6, {5}}        // INV drives node 6
        };

        // Additional circuit for further testing

        SubjectGraph circuit3;
        circuit3.VectorNode = {
            {node::type::PI, {}, 0},        // node 0
            {node::type::PI, {}, 1},        // node 1
            {node::type::PI, {}, 2},        // node 2
            {node::type::NAND, {0, 1}, -1}, // node 3
            {node::type::INV, {3}, -1},     // node 4
            {node::type::NAND, {4, 2}, -1}, // node 5
            {node::type::INV, {5}, -1}      // node 6
        };
        circuit3.root = 6;

        std::vector<ExpectedCost> expected3 = {
            {0, -1}, // node 0: PI
            {0, -1}, // node 1: PI
            {0, -1}, // node 2: PI
            {12, 0}, // node 3: NAND2
            {16, 4}, // node 4: AND2 (16) beats INV + NAND2 (20)
            {16, 2}, // node 5: NAND3 (16) beats NAND2 on {4,2} (28)
            {24, 1}  // node 6: INV on {5} (8 + 16) beats AND2 on {4,2} (32)
        };

        auto r1 = dp_cover(circuit, patterns);
        problems += extract_test(r1, 3, expectedCells1, "AND2 Circuit");

        auto r2 = dp_cover(circuit2, patterns);
        problems += extract_test(r2, 6, expectedCells2, "AO121 Circuit");

        auto r3 = dp_cover(circuit3, patterns);
        problems += dp_cover_test(circuit3, patterns, expected3, "Chain Circuit");
        problems += extract_test(r3, 6, expectedCells3, "Chain Circuit");

        // ----------------- Test for cover_to_sop & new decompose ------------------- //
        std::vector<std::string> names = {"a", "b", "c"};
        std::vector<lss::Cube> cout_cover = from_string_multiple_strs({"11-", "1-1", "-11"});
        std::vector<lss::Cube> sum_cover = from_string_multiple_strs({"001", "010", "100", "111"});

        std::vector<lss::Cube> big_cover = from_string_multiple_strs({"1-0-", "-11-", "0--1", "-0-0", "11-1", "0100"});

        SOP s1 = cover_to_sop(cout_cover, names);
        SOP s2 = cover_to_sop(sum_cover, names);
        names.push_back("d");
        SOP s3 = cover_to_sop(big_cover, names);

        SubjectGraph g1 = decompose(s1, 3);
        SubjectGraph g2 = decompose(s2, 3);
        SubjectGraph g3 = decompose(s3, 4);

        auto truthTableGen = [](int n)
        {
            int totalRows = 1 << n; // 2^n rows
            std::vector<std::vector<bool>> table(totalRows, std::vector<bool>(n));

            for (int i = 0; i < totalRows; ++i)
            {
                for (int j = 0; j < n; ++j)
                {
                    table[i][j] = ((i >> (n - 1 - j)) & 1) != 0;
                }
            }

            return table;
        };

        auto cover_value = [](const std::vector<lss::Cube> &cover, const std::vector<bool> &row) -> bool
        {
            for (lss::Cube const &c : cover)
            {
                std::size_t match_count = 0;
                for (std::size_t i = 0; i < c.num_vars(); i++)
                {
                    lss::Lit state = c.get(i);
                    if (state == lss::Lit::One)
                    {
                        if (row.at(i))
                            match_count += 1;
                    }
                    else if (state == lss::Lit::Zero)
                    {
                        if (!row.at(i))
                            match_count += 1;
                    }
                    else
                    {
                        match_count += 1; // DontCare always matches
                    }
                }
                if (match_count == c.num_vars())
                {
                    return true;
                }
            }
            return false;
        };
        auto rowlist3 = truthTableGen(3); // Combinations of 3 variables
        auto rowlist4 = truthTableGen(4); // Combinations of 4 variables
        int j = 0;
        for (auto const &r : rowlist3)
        {
            if (evaluate_graph(g1, r) != cover_value(cout_cover, r))
            {
                problems += 1;
                std::cerr << "ERROR: Graph evaluation not matching with cover evaluation at case cout at row:  " << std::to_string(j) << std::endl;
            }

            if (evaluate_graph(g2, r) != cover_value(sum_cover, r))
            {
                problems += 1;
                std::cerr << "ERROR: Graph evaluation not matching with cover evaluation at case sum at row:  " << std::to_string(j) << std::endl;
            }
            j += 1;
        }
        j = 0;
        for (auto const &r : rowlist4)
        {
            if (evaluate_graph(g3, r) != cover_value(big_cover, r))
            {
                problems += 1;
                std::cerr << "ERROR: Graph evaluation not matching with cover evaluation at case big at row:  " << std::to_string(j) << std::endl;
            }
            j += 1;
        }

        // -------------  Test for write_to_verilog  ----------------- //

        MappedNetlist m;
        m.module_name = "chain";
        m.input_list = {"a", "b", "c"};
        m.output_list = {"f"};

        cell_instance u0;
        u0.cell_name = "NAND3";
        u0.instance_name = "U0";
        u0.pin_to_net_connections = {
            {"A", "a"}, {"B", "b"}, {"C", "c"}, {"Y", "n5"}};

        cell_instance u1;
        u1.cell_name = "INV";
        u1.instance_name = "U1";
        u1.pin_to_net_connections = {
            {"A", "n5"}, {"Y", "f"}};

        m.instance_list = {u0, u1};

        std::string verilogtest = write_to_verilog(m);
        std::string expectedverilog =
            "module chain(a, b, c, f);\n"
            "input a, b, c;\n"
            "output f;\n"
            "wire n5;\n"
            "NAND3 U0 (.A(a) ,.B(b) ,.C(c) ,.Y(n5));\n"
            "INV U1 (.A(n5) ,.Y(f));\n"
            "endmodule";

        if (verilogtest != expectedverilog){
            problems+=1;
            std::cerr<<"ERROR: Expected\n" + expectedverilog +"\n but got: \n" + verilogtest << std::endl;
        }
        if (problems > 0)
        {
            std::cerr << "Number of problems: " << problems << std::endl;
            return 1;
        }
        else
        {
            std::cout << "ALL TESTS PASSED" << std::endl;
            return 0;
        }
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}