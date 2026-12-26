#include <iostream>
#include <vector>
#include "gates.hpp"
#include "techmap.hpp"
#include "decompose.hpp"
#include "mapped_netlist.hpp"
#include <algorithm>
#include <string>
#include <stdexcept>

static int count_inputs(const Gate &g)
{
    int num_inputs = static_cast<int>(std::count_if(g.pins.begin(), g.pins.end(),
                                                    [](const pin &p)
                                                    { return p.direction == pin::pinDirections::Input; }));
    return num_inputs;
}

std::vector<pattern> build_patterns()
{
    std::vector<Gate> Gates = build_library();
    int i = 0;
    std::vector<pattern> patternvector;
    for (const Gate &g : Gates)
    {
        int num_inputs = count_inputs(g);
        SubjectGraph graph = decompose(g.function, num_inputs);
        pattern p;
        p.area = g.Variants.at(0).area; // Using any variant for now, will fix later
        p.gateIndex = i;
        p.patternGraph = graph;
        p.patternName = g.gate_name;
        p.num_inputs = num_inputs;
        i += 1;
        patternvector.push_back(p);
    }
    return patternvector;
}

static bool match_here(const SubjectGraph &patternGraph, const int &patternNode, const SubjectGraph &circuitGraph, const int &circuitNode, std::vector<int> &bindings)
{
    const node &pnode = patternGraph.VectorNode.at(patternNode);
    node::type ptype = pnode.NodeType;

    const node &cnode = circuitGraph.VectorNode.at(circuitNode);
    node::type ctype = cnode.NodeType;

    if (ptype == node::type::PI)
    {
        int pinNumber = pnode.pinIndex;
        if (bindings.at(pinNumber) == (-1))
        {
            bindings.at(pinNumber) = circuitNode;
            return true;
        }
        else
            return bindings.at(pinNumber) == circuitNode;
    }
    else if (ptype == node::type::INV)
    {
        if (ctype != ptype)
        {
            return false;
        }
        return match_here(patternGraph, pnode.Inputs.at(0), circuitGraph, cnode.Inputs.at(0), bindings); // Recursively
    }
    else if (ptype == node::type::NAND)
    {
        if (ctype != node::type::NAND)
        {
            return false;
        }
        std::vector<int> bindingscopy = bindings;
        if (match_here(patternGraph, pnode.Inputs.at(0), circuitGraph, cnode.Inputs.at(0), bindings) && match_here(patternGraph, pnode.Inputs.at(1), circuitGraph, cnode.Inputs.at(1), bindings))
        { // Straight order
            return true;
        }
        else
            bindings = bindingscopy;

        if (match_here(patternGraph, pnode.Inputs.at(0), circuitGraph, cnode.Inputs.at(1), bindings) && match_here(patternGraph, pnode.Inputs.at(1), circuitGraph, cnode.Inputs.at(0), bindings))
        { // Crossed order
            return true;
        }
        else
        {
            bindings = bindingscopy;
            return false;
        }
    }
    else
    {
        throw std::invalid_argument("Unknown node type");
    }
}

std::vector<match> find_matches(const SubjectGraph &circuitGraph, int circuitNode, const std::vector<pattern> &patterns)
{
    std::vector<match> result;
    int i = 0;
    for (const pattern &p : patterns)
    {
        std::vector<int> bindings(p.num_inputs, -1);
        if (match_here(p.patternGraph, p.patternGraph.root, circuitGraph, circuitNode, bindings))
        {
            match m;
            m.patternIndex = i;
            m.bindings = bindings;
            result.push_back(m);
        }
        i += 1;
    }
    return result;
}

std::vector<tmap_result> dp_cover(const SubjectGraph &circuit, const std::vector<pattern> &patterns)
{
    std::vector<tmap_result> resultvector;
    int k = 0; // node counter
    for (const node &n : circuit.VectorNode)
    {
        tmap_result result;
        if (n.NodeType == node::type::PI)
        {
            result.bestCost = 0;
        }
        else
        {
            std::vector<match> matches = find_matches(circuit, k, patterns);
            if (matches.size() == 0)
            {
                throw std::runtime_error("No matches found at node " + std::to_string(k));
            }

            for (const match &m : matches)
            {
                const pattern &p = patterns.at(m.patternIndex);
                int total = p.area;

                for (const int &b : m.bindings)
                {
                    total += resultvector.at(b).bestCost;
                }
                if (total < result.bestCost)
                {
                    result.bestCost = total;
                    result.bestMatch = m;
                }
            }
        }
        k += 1;
        resultvector.push_back(result);
    }
    return resultvector;
}

static void extract_node(const std::vector<tmap_result> &result, int nodeIndex, std::vector<bool> &visited, std::vector<mapped_cell> &output)
{

    if (visited.at(nodeIndex) == true)
    {
        return;
    }
    else
        visited.at(nodeIndex) = true;
    if (result.at(nodeIndex).bestMatch.patternIndex == -1)
    {
        return; // Nothing to place, it's a PI
    }
    else
    {
        for (int n : result.at(nodeIndex).bestMatch.bindings)
        {
            extract_node(result, n, visited, output);
        }
        mapped_cell m;
        m.inputNodes = result.at(nodeIndex).bestMatch.bindings;
        m.patternIndex = result.at(nodeIndex).bestMatch.patternIndex;
        m.outputNode = nodeIndex;
        output.push_back(m);
    }
}

std::vector<mapped_cell> top_down_extractor(const std::vector<tmap_result> &resultTable, int rootNode)
{
    std::vector<bool> visited(resultTable.size(), false);
    std::vector<mapped_cell> output;
    extract_node(resultTable, rootNode, visited, output);
    return output;
}

SOP cover_to_sop(const std::vector<lss::Cube> &cover, const std::vector<std::string> &var_names)
{
    if (cover.size() == 0)
    {
        throw std::invalid_argument("cover_to_sop: empty cover (constant 0)");
    }

    SOP result;
    int k = 0; // for error messages
    for (const lss::Cube &c : cover)
    {
        if (c.num_vars() != var_names.size())
        {
            throw std::invalid_argument("cover_to_sop: cube " + std::to_string(k) + " has " +
                                        std::to_string(c.num_vars()) + " variables but " +
                                        std::to_string(var_names.size()) + " names were given");
        }
        Term t;
        for (std::size_t i = 0; i < c.num_vars(); i++)
        {
            lss::Lit state = c.get(i);
            if (state == lss::Lit::DontCare)
            {
                continue;
            }
            else if (state == lss::Lit::One)
            {
                Literal l;
                l.literal_name = var_names.at(i);
                l.polarity = Literal::LiteralPolarity::Normal;
                l.pinIndex = static_cast<int>(i);
                t.Literals.push_back(l);
            }
            else if (state == lss::Lit::Zero)
            {
                Literal l;
                l.literal_name = var_names.at(i);
                l.polarity = Literal::LiteralPolarity::Negated;
                l.pinIndex = static_cast<int>(i);
                t.Literals.push_back(l);
            }
            else
                throw std::invalid_argument("cover_to_sop: cube " + std::to_string(k) + " has an invalid literal");
        }

        if (t.Literals.size() == 0)
        {
            throw std::invalid_argument("cover_to_sop: cube " + std::to_string(k) + " has no literals (constant 1)");
        }
        result.Terms.push_back(t);
        k += 1;
    }

    result.Inverted_Flag = SOP::InvertedFlag::Normal;
    return result;
}

static std::string net_name_for_node(const int &node_number, std::vector<std::string> const &var_names, std::string const &output_name, const SubjectGraph &Graph){ // Helper function
    node n = Graph.VectorNode.at(node_number);
    if (n.NodeType == node::type::PI){
        return var_names.at(n.pinIndex);
    } else if (node_number == Graph.root){
        return output_name;
    } else{ return ("n" + std::to_string(node_number));}
}

MappedNetlist cells_to_netlist(const std::vector<mapped_cell>&mappedcells,std::vector<pattern> const &patterns, std::vector<std::string> const &var_names, std::string const &output_name, SubjectGraph const &Graph, const std::string &module_name){
    std::vector<Gate>gates = build_library();
    MappedNetlist result;
    result.input_list = var_names;
    result.output_list = {output_name};
    result.module_name = module_name;
    int i = 0;
    for (const mapped_cell &c: mappedcells){
        Gate &g = gates.at(patterns.at(c.patternIndex).gateIndex);
        cell_instance U;
        U.instance_name = "U" + std::to_string(i);
        U.cell_name = g.gate_name;
        int k = 0;
        for (const pin &p: g.pins){
            std::string net_name;
            if (p.direction == pin::pinDirections::Input){
                net_name = net_name_for_node(c.inputNodes.at(k),var_names,output_name, Graph);
                k+=1;
            } else {
                net_name = net_name_for_node(c.outputNode, var_names, output_name, Graph);
            }
            pin_to_net pn;
            pn.net_name = net_name;
            pn.pin_name = p.name;
            U.pin_to_net_connections.push_back(pn);
        }
        result.instance_list.push_back(U);
        i+=1;
    }
    return result;
}  

std::string write_to_verilog(const MappedNetlist &m){
    // Creation of initial line
    std::string result;
    std::string initial_line;
    std::string inputliststr; // Input list string
    inputliststr.append("(");
    for (std::size_t i = 0; i<m.input_list.size(); i++){
        inputliststr.append(m.input_list.at(i) + ", ");
    }
    
    initial_line.append(inputliststr);
    initial_line.append(m.output_list.at(0)); // Hardcoded for now, assuming one output
    initial_line.append(");");
    result.append("module " + m.module_name +initial_line);
    
    // Creation of input line
    result.append("\ninput " + inputliststr.substr(1, inputliststr.length()-3) + ";");
    // Creation of output line
    result.append("\noutput "+m.output_list.at(0) + ";");
    // Wire Names condition 
    std::set<std::string> wire_names;
    for (const cell_instance &U: m.instance_list){
        for (const pin_to_net &pn : U.pin_to_net_connections){
            wire_names.insert(pn.net_name);
        }
    }
    for (const std::string &input_name : m.input_list){
        wire_names.erase(input_name);
    }
    for (const std::string &output_name : m.output_list){
        wire_names.erase(output_name);
    }  

    // Creation of wire line
    if (wire_names.empty() == false){
        std::string wire_line;
        for (const std::string &wire: wire_names){
            wire_line.append(wire+" ,");
        }
        wire_line = wire_line.substr(0,wire_line.length()-2);
        wire_line.append(";");
        result.append("\nwire "  + wire_line);
    }

    // Instance line generation

    for(const cell_instance &c: m.instance_list){
        std::string pin_line;
        for (const pin_to_net &pn: c.pin_to_net_connections){
            pin_line.append("."+pn.pin_name+"(" + pn.net_name + ")" + " ,");
        }
        pin_line = pin_line.substr(0,pin_line.length()-2);
        result.append("\n" + c.cell_name+ " " + c.instance_name + " (" + pin_line + ");");
    }
    // end module line
    result.append("\nendmodule");

    return result;
}