#pragma once
#include <string>
#include <vector>
struct pin_to_net{
    std::string pin_name;
    std::string net_name;
};
struct cell_instance{
    std::string cell_name;
    std::string instance_name;
    std::vector<pin_to_net> pin_to_net_connections;
};

struct MappedNetlist{ // To move later, it needs to be integrated with other contributor's variant.
    std::string module_name;
    std::vector<std::string> input_list;
    std::vector<std::string> output_list;
    std::vector<cell_instance> instance_list;
};