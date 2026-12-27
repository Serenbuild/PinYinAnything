#pragma once
#include <algorithm>
#include <cstdlib>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace pya {
// Index only the bundled phrases. No user text is used to build these buckets.
class Spelling {
    struct Word {
        std::string key, text;
        int weight;
        std::vector<unsigned char> ends;
    };
    static constexpr std::size_t maximum=32;
    std::vector<Word> words_;
    std::array<std::vector<unsigned>,maximum+1> lengths_;
    std::array<std::vector<unsigned>,26> initials_;

    // Each bit marks a reachable input position after consuming a syllable.
    // A syllable can consume either its first letter or its full spelling.
    static bool mixed(std::string_view input,const Word& word,bool fuzzy) {
        if (word.ends.size()>input.size() || (!fuzzy && word.key.size()<=input.size())) return false;
        std::uint64_t positions=1;
        std::size_t start=0;
        for (auto end:word.ends) {
            auto syllable=std::string_view(word.key).substr(start,end-start);
            start=end;
            std::uint64_t next=0;
            for (std::size_t at=0;at<input.size();++at) {
                if (!(positions & (1ULL<<at))) continue;
                auto tail=input.substr(at);
                if (tail.front()==syllable.front()) {
                    if (!fuzzy) next|=1ULL<<(at+1);
                    if (tail.substr(0,syllable.size())==syllable)
                        next|=1ULL<<(at+syllable.size());
                }
                if (!fuzzy) continue;
                auto a=syllable,b=tail;
                const char c=a.front();
                if (c=='n' || c=='l') {
                    if (b.front()!='n' && b.front()!='l') continue;
                    a.remove_prefix(1); b.remove_prefix(1);
                } else if (c=='z' || c=='s' || c=='c') {
                    if (b.front()!=c) continue;
                    a.remove_prefix(1); b.remove_prefix(1);
                    if (!a.empty() && a.front()=='h') a.remove_prefix(1);
                    if (!b.empty() && b.front()=='h') b.remove_prefix(1);
                }
                bool nasal=a.size()>=2 && (a.substr(a.size()-2)=="an" ||
                    a.substr(a.size()-2)=="en" || a.substr(a.size()-2)=="in");
                if (a.size()>=3 && (a.substr(a.size()-3)=="ang" ||
                    a.substr(a.size()-3)=="eng" || a.substr(a.size()-3)=="ing")) {
                    a.remove_suffix(1);
                    nasal=true;
                }
                if (b.substr(0,a.size())!=a) continue;
                auto pos=input.size()-b.size()+a.size();
                next|=1ULL<<pos;
                if (nasal && pos<input.size() && input[pos]=='g') next|=1ULL<<(pos+1);
            }
            if (!next) return false;
            positions=next;
        }
        return positions & (1ULL<<input.size());
    }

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
    void add(const std::string& key,const std::string& text,int weight,
             const std::vector<std::size_t>& cuts) {
        if (key.size()>maximum) return;
        auto id=static_cast<unsigned>(words_.size());
        words_.push_back({key,text,weight,{cuts.begin(),cuts.end()}});
        words_.back().ends.push_back(static_cast<unsigned char>(key.size()));
        lengths_[key.size()].push_back(id);
        initials_[key.front()-'a'].push_back(id);
    }

    std::vector<std::string> suggest(const std::string& input,bool fuzzy,bool exact) const {
        const auto n=input.size();
        if (n<4 || n>maximum) return {};
        std::vector<Match> matches;
        if (!exact) for (auto size=n-1;size<=std::min(n+1,maximum);++size) {
            for (auto id:lengths_[size]) {
                const auto& word=words_[id];
                int quality=similarity(input,word.key);
                if (quality) matches.push_back({quality*256+word.weight,&word});
            }
        }
        auto search=[&](char initial) {
            for (auto id:initials_[initial-'a']) {
                const auto& word=words_[id];
                if (word.key==input) continue;
                int quality=0;
                if (!exact && mixed(input,word,false)) quality=7;
                else if (fuzzy && mixed(input,word,true)) quality=6;
                else if (!exact && word.key.size()<=n+4 && word.key.compare(0,n,input)==0)
                    quality=1;
                if (quality) matches.push_back({quality*256+word.weight,&word});
            }
        };
        search(input.front());
        if (fuzzy && (input.front()=='n' || input.front()=='l'))
            search(input.front()=='n'?'l':'n');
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
