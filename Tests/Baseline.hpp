#pragma once
#include "../Core/Engine.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>

// Last column: strongest known bucket (1 = first, 5 = top five, 0 = miss).
// Preserve individual successes even if a gain elsewhere offsets a regression.
inline bool testBaseline(const pya::Lexicon& lex) {
    struct Stats { int total=0, first=0, five=0; };
    std::map<std::string,Stats> results;
    std::ifstream input("Tests/baseline.tsv");
    std::string group,key,expected;
    int best;
    bool ok=true;
    while (input >> group >> key >> expected >> best) {
        pya::Session session;
        for (char c:key) session.key(c,lex);
        const auto& v=session.choices();
        auto it=std::find(v.begin(),v.end(),expected);
        bool first=it!=v.end() && it==v.begin();
        bool five=it!=v.end() && it-v.begin()<5;
        auto& stats=results[group];
        ++stats.total;
        stats.first+=first;
        stats.five+=five;
        if (!(best==0 || (best==1 && first) || (best==5 && five))) {
            std::cerr<<"Regression in "<<key<<'\n';
            ok=false;
        }
    }
    for (const auto& entry:results) {
        const auto& s=entry.second;
        std::cout<<entry.first<<": first "<<s.first<<'/'<<s.total
                 <<", top 5 "<<s.five<<'/'<<s.total<<'\n';
        if (s.total!=10) ok=false;
    }
    return ok && input.eof() && results.size()==4;
}

inline bool testContext(const pya::Lexicon& lex) {
    std::ifstream file("Tests/context.tsv");
    std::string key,expected;
    int hits=0,rows=0;
    while (file>>key>>expected) {
        pya::Session s;
        for (auto c:key) s.key(c,lex);
        if (s.key(' ',lex).commit==expected) ++hits;
        else std::cerr<<"Context regression for "<<key<<'\n';
        ++rows;
    }
    std::cout<<"Context commits "<<hits<<'/'<<rows<<'\n';
    return file.eof() && hits==rows && rows>=48;
}
