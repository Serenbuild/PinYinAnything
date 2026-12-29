#pragma once
#include "../Core/Engine.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <unordered_map>

// Every word from the open list is offered for its own spelling.
inline bool testLexicon(const pya::Lexicon& lex) {
    std::ifstream in("Data/lexicon.tsv");
    std::string line;
    std::getline(in,line);
    int total=0, first=0, page=0;
    while (std::getline(in,line)) {
        const auto a=line.find('\t'), b=line.find('\t',a+1);
        auto key=line.substr(0,a);
        const auto text=line.substr(a+1,b-a-1);
        key.erase(std::remove(key.begin(),key.end(),'\''),key.end());
        const auto list=lex.lookup(key);
        const auto it=std::find(list.begin(),list.end(),text);
        if (it==list.end()) { std::cerr<<"Unreachable "<<key<<' '<<text<<'\n'; return false; }
        ++total;
        first+=it==list.begin();
        page+=it-list.begin()<int(pya::pageSize);
    }
    std::cout<<"Open word list: "<<first<<" first, "<<page<<'/'<<total<<" on first page\n";
    return total>40000;
}

// This measures the reachability of bundled spellings, not field accuracy.
inline bool testShortWords(const pya::Lexicon& lex) {
    struct Count { int total=0, first=0, page=0; } stats[5];
    std::unordered_map<std::string,int> groups, visible;
    for (auto name:{"words","technical","everyday"}) {
        std::ifstream in(std::string("Data/")+name+".tsv");
        std::string key,text;
        int weight;
        while (in>>key>>text>>weight) {
            auto length=1+std::count(key.begin(),key.end(),'\'');
            if (length<2 || length>4) continue;
            key.erase(std::remove(key.begin(),key.end(),'\''),key.end());
            pya::Session input;
            for (char c:key) if (!input.key(c,lex).handled) return false;
            const auto& candidates=input.choices();
            auto it=std::find(candidates.begin(),candidates.end(),text);
            auto& count=stats[length];
            ++count.total;
            count.first+=it!=candidates.end() && it==candidates.begin();
            count.page+=it!=candidates.end() && it-candidates.begin()<int(pya::pageSize);
            if (it==candidates.end()) return false;
            ++groups[key];
            auto rank=static_cast<std::size_t>(it-candidates.begin());
            if (rank<pya::pageSize) ++visible[key];
            else std::cout<<"Outside first page: "<<key<<" "<<text<<"\n";
            for (std::size_t page=0;page<rank/pya::pageSize;++page)
                if (!input.key(PYA_KEY_PAGE_DOWN,lex).handled) return false;
            char select=rank==0 ? ' ' : char('1'+rank%pya::pageSize);
            if (input.key(select,lex).commit!=text || !input.raw().empty()) {
                std::cerr<<"Short word selection failed: "<<key<<" "<<text<<"\n";
                return false;
            }
        }
        if (!in.eof()) return false;
    }
    bool ok=true;
    for (int i=2;i<=4;++i) {
        const auto& s=stats[i];
        std::cout<<i<<"-character terms: "<<s.first<<" first, "<<s.page<<"/"<<s.total<<" on first page\n";
        if (!s.total) ok=false;
    }
    // Six valid homophones cannot all occupy five slots.
    for (const auto& group:groups)
        if (visible[group.first]<std::min(group.second,int(pya::pageSize))) ok=false;
    return ok;
}
