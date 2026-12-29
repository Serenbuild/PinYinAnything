#pragma once
#include "Pack.hpp"
#include <string>
#include <utility>
#include <vector>

namespace pya {
// Word lists the user imports, such as .scel files. They hold public words, not
// what was typed, and stay apart from the personal dictionary.
class Cells {
public:
    static constexpr std::size_t capacity=100000, fileLimit=16<<20, storeLimit=8<<20;
    struct List {
        std::string title;
        std::vector<std::pair<std::string,std::string>> words; // xi'an, 西安
    };
    const std::vector<List>& lists() const { return lists_; }
    std::size_t size() const;
    // Reads a .scel file. A list with the same title is replaced.
    bool import(const std::string& scel,const Pack& known);
    bool remove(const std::string& title);
    std::string store() const;
    bool restore(const std::string& bytes,const Pack& known);
private:
    std::vector<List> lists_;
};
}
