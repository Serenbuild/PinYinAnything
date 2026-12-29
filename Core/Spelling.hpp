#pragma once
#include "Pack.hpp"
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
        std::string_view key, text; // In the dictionary, which outlives the index.
        int weight;
        Cuts cuts;
        std::size_t size() const { return cuts.size()+1; }
        std::size_t end(std::size_t i) const { return i<cuts.size() ? cuts.data[i] : key.size(); }
    };
    static constexpr std::size_t maximum=32;
    std::vector<Word> words_;
    std::array<std::vector<unsigned>,maximum+1> lengths_;
    std::array<std::vector<unsigned>,26> initials_;
    // One edit of a 5+ letter query cannot change both two-letter ends.
    // Buckets store insertion ids so equal-score suggestions keep their order.
    std::array<std::vector<unsigned>,26*26> front_, back_;
    static unsigned pairIndex(std::string_view pair) {
        return unsigned(pair[0]-'a')*26+unsigned(pair[1]-'a');
    }

    // Each bit marks a reachable input position after consuming a syllable.
    // A syllable can consume either its first letter or its full spelling.
    static bool mixed(std::string_view input,const Word& word,bool fuzzy) {
        if (word.size()>input.size() || (!fuzzy && word.key.size()<=input.size())) return false;
        std::uint64_t positions=1;
        std::size_t start=0;
        for (std::size_t i=0;i<word.size();++i) {
            const auto end=word.end(i);
            auto syllable=word.key.substr(start,end-start);
            start=end;
            std::uint64_t next=0;
            while (positions) {
                auto at=static_cast<std::size_t>(__builtin_ctzll(positions));
                positions&=positions-1;
                if (at==input.size()) break;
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
    void add(std::string_view key,const Entry& entry) {
        if (key.size()>maximum) return;
        auto id=static_cast<unsigned>(words_.size());
        words_.push_back({key,entry.text,entry.weight,entry.cuts});
        if (key.size()>=3 && key.size()<=5) lengths_[key.size()].push_back(id);
        initials_[key.front()-'a'].push_back(id);
        if (key.size()>=4) {
            front_[pairIndex(key)].push_back(id);
            back_[pairIndex(key.substr(key.size()-2))].push_back(id);
        }
    }

    std::vector<std::string> suggest(const std::string& input,bool fuzzy,bool exact) const {
        const auto n=input.size();
        if (n<4 || n>maximum || input.find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=std::string::npos) return {};
        std::vector<Match> matches;
        auto check=[&](unsigned id) {
            const auto& word=words_[id];
            if (word.key.size()+1<n || word.key.size()>n+1) return;
            int quality=similarity(input,word.key);
            if (quality) matches.push_back({quality*256+word.weight,&word});
        };
        if (!exact && n==4) {
            // A transposition in the middle of a four-letter word can hit both ends.
            for (auto size=n-1;size<=n+1;++size)
                for (auto id:lengths_[size]) check(id);
        } else if (!exact) {
            const auto& a=front_[pairIndex(input)];
            const auto& b=back_[pairIndex(std::string_view(input).substr(n-2))];
            std::size_t i=0,j=0;
            while (i<a.size() || j<b.size()) {
                auto id=(j==b.size() || (i<a.size() && a[i]<b[j])) ? a[i] : b[j];
                if (i<a.size() && a[i]==id) ++i;
                if (j<b.size() && b[j]==id) ++j;
                check(id);
            }
            // Previously the scan visited shorter keys before longer ones.
            std::stable_sort(matches.begin(),matches.end(),[](const Match& a,const Match& b) {
                return a.word->key.size()<b.word->key.size();
            });
        }
        auto search=[&](char initial) {
            for (auto id:initials_[initial-'a']) {
                const auto& word=words_[id];
                if (word.key==input) continue;
                if (!fuzzy && input[1]!=word.key[1] && input[1]!=word.key[word.end(0)]) continue;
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
                out.emplace_back(match.word->text);
            if (out.size()==5) break;
        }
        return out;
    }
};
}
