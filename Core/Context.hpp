#pragma once
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

namespace pya {
// Sparse boundary counts compiled from short, authored word sequences.
// Keep two Han characters on either side at most. Only the current candidate
// path reaches score(); nothing is collected across selections or clients.
class ContextModel {
    using Key=std::uint64_t;
    std::unordered_map<Key,unsigned> counts_;
    static Key pair(std::string_view left,std::size_t n,std::string_view right) {
        // Each lexicon character occupies three UTF-8 bytes and fits in 16 bits.
        auto pack=[](std::string_view s,std::size_t i,std::size_t end) {
            Key value=0;
            for (;i+2<end;i+=3) {
                const auto* b=reinterpret_cast<const unsigned char*>(s.data()+i);
                value=(value<<16) | ((b[0]&15)<<12) | ((b[1]&63)<<6) | (b[2]&63);
            }
            return value;
        };
        return (pack(left,left.size()-n,left.size())<<32) |
            pack(right,0,std::min<std::size_t>(6,right.size()));
    }
public:
    explicit ContextModel(const std::string& file) {
        std::ifstream in(file);
        std::string line;
        while (std::getline(in,line)) {
            if (line.empty() || line.front()=='#') continue;
            std::istringstream row(line);
            std::string prev,word;
            while (row>>word) {
                if (word.size()%3 || word.size()>18)
                    throw std::runtime_error("Invalid context token");
                if (!prev.empty()) {
                    auto n=std::min<std::size_t>(6,prev.size());
                    ++counts_[pair(prev,n,word)];
                }
                prev=word;
            }
        }
        if (!in.eof() || counts_.empty()) throw std::runtime_error("Missing context data");
    }
    int score(std::string_view left,std::string_view right) const {
        for (auto n:{6u,3u}) {
            if (left.size()<n || static_cast<unsigned char>(left[left.size()-n])<128) continue;
            auto it=counts_.find(pair(left,n,right));
            // Saturate the boost so repeated examples cannot swamp the beam.
            if (it!=counts_.end()) return 34+6*int(std::min(4u,it->second));
        }
        return 0;
    }
};
}
