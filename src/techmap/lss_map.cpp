#include <iostream>
#include <vector>
#include <fstream>
#include <filesystem>
#include <string>
#include <stdexcept>
#include "techmap.hpp"
#include "lss/minimize.hpp"
#include "lss/parser.hpp"

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        std::cerr << "ERROR: Usage lssmap <input.pla><output.dir>" << std::endl;
        return 2;
    }
    try
    {
        std::string pla_path = argv[1];
        std::string out_dir = argv[2];
        std::filesystem::create_directories(out_dir);
        std::vector<pattern> patterns = build_patterns();
        std::vector<lss::BoolFunction> functionList = lss::parse_file(pla_path);
        for (const lss::BoolFunction &func : functionList)
        {
            lss::MinimizeResult minimizedFunc = lss::minimize_exact(func);
            SOP sop = cover_to_sop(minimizedFunc.cover, func.var_names);
            SubjectGraph graphResult = decompose(sop, func.num_vars());

            std::vector<tmap_result> table = dp_cover(graphResult, patterns);
            std::vector<mapped_cell> cells = top_down_extractor(table, graphResult.root);
            std::string module_name = "mapped_" + func.name;
            MappedNetlist Mappednetlist = cells_to_netlist(cells, patterns, func.var_names, func.name, graphResult, module_name);
            std::string Result = write_to_verilog(Mappednetlist);
            std::filesystem::path file_path = std::filesystem::path(out_dir) / (func.name + ".v");
            std::ofstream outfile(file_path);
            if(!outfile){
                throw std::runtime_error("ERROR: Wrong path detected, cannot open " + file_path.string());
            }
            outfile << Result << "\n";
            int area=0;
            for(const mapped_cell &c:  cells){
                area += patterns.at(c.patternIndex).area;
            }
            std::cout<<"------------------SUMMARY of " + func.name + "------------------" + "\nNumber of cells: " + std::to_string(cells.size()) + "\nTotal cell area: " << area << std::endl; 
        }

        return 0;
        
    }
    
    catch (const std::exception &e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}