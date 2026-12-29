#pragma once
#include <string>
#include <utility>
#include <vector>
// A synthetic .scel file with one record per word.
inline std::string cellFile(const std::string& title,const std::vector<std::pair<std::string,std::string>>& words) {
    std::string out;
    auto number=[&](unsigned n,int size=2) { for (int i=0;i<size;++i) out+=char(n>>(8*i)&255); };
    auto wide=[](const std::string& s) {
        std::string u;
        for (std::size_t i=0;i<s.size();) {
            const unsigned char c=s[i];
            unsigned code=c;
            if (c<0x80) ++i;
            else { code=(c&15)<<12|(s[i+1]&63)<<6|(s[i+2]&63); i+=3; }
            u+=char(code&255); u+=char(code>>8);
        }
        return u;
    };
    out.assign("\x40\x15\0\0\x44" "CS\x01",8);
    out.resize(0x130,'\0');
    out+=wide(title);
    out.resize(0x1540,'\0');
    std::vector<std::string> table;
    std::vector<std::vector<unsigned>> keys;
    for (const auto& [key,word]:words) {
        keys.emplace_back();
        for (std::size_t from=0;from<=key.size();) {
            const auto end=std::min(key.find('\'',from),key.size());
            const auto part=key.substr(from,end-from);
            std::size_t id=0;
            while (id<table.size() && table[id]!=part) ++id;
            if (id==table.size()) table.push_back(part);
            keys.back().push_back(unsigned(id));
            from=end+1;
        }
    }
    number(unsigned(table.size()),4);
    for (std::size_t i=0;i<table.size();++i) { number(unsigned(i)); number(unsigned(table[i].size()*2)); out+=wide(table[i]); }
    for (std::size_t i=0;i<words.size();++i) {
        number(1); number(unsigned(keys[i].size()*2));
        for (auto id:keys[i]) number(id);
        const auto text=wide(words[i].second);
        number(unsigned(text.size())); out+=text;
        number(10); out.append(10,'\0');
    }
    return out;
}
