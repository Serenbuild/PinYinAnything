#pragma once
#include <algorithm>
#include <cstdlib>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace pya {
// Index only the bundled phrases. No user text is used to build these buckets.
class Spelling {
    struct Word {
        std::string key, text;
        int weight;
    };
    static constexpr std::size_t maximum=32;
    std::array<std::vector<Word>,maximum+1> lengths_;

    static bool neighbors(char a,char b) {
        // QWERTY stagger in quarter-key units. Accept horizontal and diagonal neighbors.
        constexpr std::string_view rows[]={"qwertyuiop","asdfghjkl","zxcvbnm"};
        constexpr int offset[]={0,1,3};
        int ax=0,ay=0,bx=0,by=0;
        for (int row=0;row<3;++row) {
            auto x=rows[row].find(a),y=rows[row].find(b);
            if (x!=rows[row].npos) { ax=4*int(x)+offset[row]; ay=row; }
            if (y!=rows[row].npos) { bx=4*int(y)+offset[row]; by=row; }
        }
        return ay==by ? std::abs(ax-bx)==4 :
            std::abs(ay-by)==1 && std::abs(ax-bx)<=3;
    }

    // Exactly one typo. Stop at the first mismatch rather than computing a
    // distance matrix, and never chain multiple edits into a guessed word.
    static int similarity(std::string_view typed,std::string_view key) {
        std::size_t i=0;
        while (i<typed.size() && i<key.size() && typed[i]==key[i]) ++i;
        if (typed.size()>key.size()) {
            if (typed.substr(i+1)!=key.substr(i)) return 0;
            return i && typed[i-1]==typed[i] ? 5 : 3;
        }
        if (typed.size()<key.size()) return typed.substr(i)==key.substr(i+1) ? 3 : 0;
        if (i==key.size()) return 0;
        if (i+1<key.size() && typed[i]==key[i+1] && typed[i+1]==key[i] &&
            typed.substr(i+2)==key.substr(i+2)) return 5;
        return typed.substr(i+1)==key.substr(i+1) && neighbors(typed[i],key[i]) ? 2 : 0;
    }

    struct Match { int score; const Word* word; };
public:
    void add(const std::string& key,const std::string& text,int weight) {
        if (key.size()<=maximum) lengths_[key.size()].push_back({key,text,weight});
    }

    std::vector<std::string> suggest(const std::string& input) const {
        const auto n=input.size();
        if (n<4 || n>maximum) return {};
        std::vector<Match> matches;
        for (auto size=n-1;size<=std::min(n+1,maximum);++size) {
            for (const auto& word:lengths_[size]) {
                int quality=similarity(input,word.key);
                if (quality) matches.push_back({quality*256+word.weight,&word});
            }
        }
        std::stable_sort(matches.begin(),matches.end(),[](const Match& a,const Match& b) {
            return a.score>b.score;
        });
        std::vector<std::string> out;
        for (const auto& match:matches) {
            if (std::find(out.begin(),out.end(),match.word->text)==out.end())
                out.push_back(match.word->text);
            if (out.size()==5) break;
        }
        return out;
    }
};
}
