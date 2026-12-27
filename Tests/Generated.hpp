#pragma once
#include "../Core/Engine.hpp"
#include <fstream>
#include <iostream>

// Synthetic coverage of bundled words only. These are not independent accuracy samples.
inline void testGenerated(const pya::Lexicon& lex) {
    struct Score { int hits=0, total=0; } swaps, missing, extra, neighbor;
    for (auto file:{"Data/words.tsv","Data/technical.tsv","Data/everyday.tsv"}) {
        std::ifstream input(file);
        std::string key,word;
        int weight;
        std::size_t row=0;
        while (input >> key >> word >> weight) {
            key.erase(std::remove(key.begin(),key.end(),'\''),key.end());
            if (key.size()<5 || key.size()>30) continue;
            auto check=[&](Score& s,const std::string& code) {
                auto results=lex.lookup(code);
                auto end=results.begin()+std::min<std::size_t>(5,results.size());
                ++s.total;
                if (std::find(results.begin(),end,word)!=end) ++s.hits;
            };
            auto pos=row++%(key.size()-1);
            auto typo=key;
            std::swap(typo[pos],typo[pos+1]);
            if (typo!=key) check(swaps,typo);
            check(missing,std::string(key).erase(pos,1));
            check(extra,std::string(key).insert(pos,1,key[pos]));
            const std::string rows="qwertyuiopasdfghjklzxcvbnm";
            auto i=rows.find(key[pos]);
            typo=key;
            typo[pos]=rows[i==9 || i==18 || i==25 ? i-1:i+1];
            check(neighbor,typo);
        }
    }
    std::cout<<"Synthetic top 5 (swap/missing/repeat/neighbor):";
    for (auto s:{swaps,missing,extra,neighbor}) std::cout<<" "<<s.hits<<'/'<<s.total;
    std::cout<<"\n";
}
