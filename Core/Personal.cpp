#include "Personal.hpp"
#include <sstream>
#include <limits>

namespace pya {
bool Personal::valid(const std::string& key,const std::string& word) {
    if (key.empty() || key.size()>36 || word.empty() || word.size()>18 ||
        word.size()%3 || key.size()<word.size()/3 || key.size()>word.size()*2) return false;
    for (char c:key) if (c<'a'||c>'z') return false;
    for (std::size_t i=0;i<word.size();i+=3) {
        unsigned char a=word[i], b=word[i+1], c=word[i+2];
        if (a<0xe4 || a>0xe9 || (a==0xe4 && b<0xb8) ||
            (b&0xc0)!=0x80 || (c&0xc0)!=0x80) return false;
    }
    return true;
}
const std::map<std::string,int>* Personal::find(const std::string& key) const {
    if (!active || !count) return nullptr;
    auto i=words.find(key);
    return i==words.end()?nullptr:&i->second;
}

bool Personal::note(const std::string& key,const std::string& word) {
    if (!valid(key,word)) return false;
    auto bucket=find(key);
    bool known=bucket && bucket->count(word);
    if (!known) {
        if (!pending.erase({key,word})) {
            if (pending.size()>=128) pending.clear();
            pending.emplace(key,word);
            return false;
        }
        // Evict a small low-score batch. Ties must not empty the whole table.
        if (count>=capacity) {
            std::size_t remaining=capacity/16;
            for (int score=1;remaining && score<=15;++score) {
                for (auto i=words.begin();remaining && i!=words.end();) {
                    auto& entries=i->second;
                    for (auto j=entries.begin();remaining && j!=entries.end();) {
                        if (j->second==score) { j=entries.erase(j); --count; --remaining; }
                        else ++j;
                    }
                    if (entries.empty()) i=words.erase(i); else ++i;
                }
            }
            for (auto& b:words) for (auto& entry:b.second)
                entry.second=std::max(1,entry.second/2);
        }
        ++count;
    }
    auto& entries=words[key];
    int& score=entries[word];
    if (score==15 && entries.size()==1) return false;
    score=std::min(15,score+2);
    for (auto& e:entries) if (e.first!=word && e.second>1) --e.second;
    return true;
}

bool Personal::confirm(const std::string& key,const std::string& word,Fragment& last,
                       std::size_t caret,double time) {
    if (!active || !valid(key,word)) { last={}; return false; }
    bool changed=note(key,word);
    // Only one adjacent pair, never a sliding transcript. Unknown caret disables joining.
    if (caret==std::numeric_limits<std::size_t>::max()) { last={}; return changed; }
    if (last.generation==generation && last.next==caret && time>=last.time &&
        time-last.time<=4 && last.word!=word && word.size()+last.word.size()<=18 &&
        key.size()>word.size()/3 && last.key.size()>last.word.size()/3) {
        changed=note(last.key+key,last.word+word) || changed;
    }
    last={key,word,caret+word.size()/3,time,generation};
    return changed;
}

void Personal::rank(const std::string& key,std::vector<std::string>& choices) const {
    auto bucket=find(key);
    if (!bucket) return;
    std::vector<std::pair<int,std::string>> sorted;
    for (const auto& e:*bucket) sorted.emplace_back(-e.second,e.first);
    std::sort(sorted.begin(),sorted.end());
    std::size_t pos=0;
    for (auto& e:sorted) {
        auto start=choices.begin()+pos;
        auto it=std::find(start,choices.end(),e.second);
        if (it==choices.end()) choices.insert(start,e.second);
        else std::rotate(start,it,it+1);
        ++pos;
    }
}

std::string Personal::snapshot() const {
    std::string out=active?"PYA1 1\n":"PYA1 0\n";
    for (const auto& b:words) for (const auto& e:b.second)
        out+=b.first+"\t"+e.first+"\t"+std::to_string(e.second)+"\n";
    return out+"END "+std::to_string(count)+"\n";
}
bool Personal::restore(const std::string& bytes) {
    if (bytes.size()>131072) return false;
    std::istringstream f(bytes);
    std::string line;
    if (!std::getline(f,line) || (line!="PYA1 0" && line!="PYA1 1")) return false;
    Personal tmp;
    tmp.active=line=="PYA1 1";
    tmp.generation=generation+1;
    while (std::getline(f,line)) {
        if (line=="END "+std::to_string(tmp.count)) {
            if (tmp.snapshot()!=bytes) return false;
            *this=std::move(tmp);
            return true;
        }
        std::istringstream row(line);
        std::string key,word;
        int score=0;
        if (!(row>>key>>word>>score) || !valid(key,word) || score<1 || score>15 ||
            tmp.count>=capacity || !tmp.words[key].emplace(word,score).second) return false;
        ++tmp.count;
    }
    return false;
}
}
