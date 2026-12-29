// Compiles the text dictionaries into the file that the app maps at launch.
#include "../Core/Pack.hpp"
#include <exception>
#include <fstream>
#include <iostream>
int main(int argc,char** argv) try {
    if (argc!=3) return 2;
    const auto bytes=pya::Pack::build(argv[1]);
    std::ofstream out(argv[2],std::ios::binary);
    out.write(bytes.data(),std::streamsize(bytes.size()));
    out.close();
    if (!out) return 1;
    std::cout<<"Packed "<<bytes.size()<<" bytes\n";
} catch (const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
