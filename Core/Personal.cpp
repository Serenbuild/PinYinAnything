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

namespace {
// Manual expansions must be printable, well-formed UTF-8, with no control,
// line separator or bidi override characters. Allow emoji including ZWJ.
bool phrase(const std::string& key,const std::string& text) {
    if (key.empty() || key.size()>64 || text.empty() || text.size()>256 ||
        text.front()==' ' || text.back()==' ') return false;
    for (char c:key) if (c<'a' || c>'z') return false;
    bool visible=false;
    for (std::size_t i=0;i<text.size();) {
        const auto lead=static_cast<unsigned char>(text[i++]);
        if (lead>=0xf5 || (lead>=0x80 && lead<0xc2)) return false;
        int n=lead<0x80?0:lead<0xe0?1:lead<0xf0?2:3;
        unsigned code=lead & (0x7f >> (n? n+1 : 0));
        for (int j=0;j<n;++j) {
            if (i==text.size()) return false;
            unsigned c=static_cast<unsigned char>(text[i++]);
            if ((c&0xc0)!=0x80) return false;
            code=(code<<6)|(c&0x3f);
        }
        if ((n==2 && code<0x800) || (n==3 && code<0x10000) ||
            code>0x10ffff || (code>=0xd800 && code<=0xdfff) ||
            code<32 || (code>=127 && code<=159) || code==0x61c ||
            (code>=0x200e && code<=0x200f) || (code>=0x2028 && code<=0x202e) ||
            (code>=0x2066 && code<=0x2069) || code==0xfeff) return false;
        visible|=code>32 && code!=0xa0 && code!=0x3000 && !(code>=0x2000 && code<=0x200d);
    }
    return visible;
}
}

bool Personal::isManual(const std::string& key,const std::string& text) const {
    auto bucket=words.find(key);
    if (bucket==words.end()) return false;
    auto it=bucket->second.find(text);
    return it!=bucket->second.end() && it->second==0;
}
bool Personal::isPinned(const std::string& key,const std::string& text) const {
    auto i=pins.find(key);
    return i!=pins.end() && i->second==text;
}
bool Personal::add(const std::string& key,const std::string& text) {
    if (manual>=manualLimit || !phrase(key,text) || !words[key].emplace(text,0).second)
        return false;
    ++manual; ++count;
    pins[key]=text;
    invalidate();
    return true;
}
bool Personal::pin(const std::string& key,const std::string& text) {
    auto i=words.find(key);
    if (i==words.end() || !i->second.count(text)) return false;
    pins[key]=text;
    invalidate();
    return true;
}
bool Personal::unpin(const std::string& key,const std::string& text) {
    if (!isPinned(key,text)) return false;
    pins.erase(key);
    invalidate();
    return true;
}
bool Personal::erase(const std::string& key,const std::string& text) {
    auto i=words.find(key);
    if (i==words.end() || !i->second.count(text)) return false;
    if (isManual(key,text)) --manual;
    if (isPinned(key,text)) pins.erase(key);
    i->second.erase(text);
    if (i->second.empty()) words.erase(i);
    --count;
    invalidate();
    return true;
}

bool Personal::note(const std::string& key,const std::string& word) {
    if (!valid(key,word)) return false;
    if (isManual(key,word)) return false;
    auto bucket=find(key);
    bool known=bucket && bucket->count(word);
    if (!known) {
        if (!pending.erase({key,word})) {
            if (pending.size()>=128) pending.clear();
            pending.emplace(key,word);
            return false;
        }
        // Evict a small low-score batch. Ties must not empty the whole table.
        if (count-manual>=capacity) {
            std::size_t remaining=capacity/16;
            for (int score=1;remaining && score<=15;++score) {
                for (auto i=words.begin();remaining && i!=words.end();) {
                    auto& entries=i->second;
                    for (auto j=entries.begin();remaining && j!=entries.end();) {
                        if (j->second==score && !isPinned(i->first,j->first)) { j=entries.erase(j); --count; --remaining; }
                        else ++j;
                    }
                    if (entries.empty()) i=words.erase(i); else ++i;
                }
            }
            if (count-manual>=capacity) return false; // Every learned entry is pinned.
            for (auto& b:words) for (auto& entry:b.second)
                if (entry.second) entry.second=std::max(1,entry.second/2);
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
    if (!learning() || !valid(key,word) || isManual(key,word)) { last={}; return false; }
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
    for (const auto& e:*bucket) {
        int priority=isPinned(key,e.first)?16:e.second;
        sorted.emplace_back(-priority,e.first);
    }
    std::sort(sorted.begin(),sorted.end());
    std::size_t pos=0;
    for (auto& e:sorted) {
        // Unpinned manual entries follow learned preferences and leave
        // the default first choice intact whenever it already exists.
        if (e.first==0 && pos==0 && !choices.empty()) {
            ++pos;
            if (choices.front()==e.second) continue;
        }
        auto start=choices.begin()+pos;
        auto it=std::find(start,choices.end(),e.second);
        if (it==choices.end()) choices.insert(start,e.second);
        else std::rotate(start,it,it+1);
        ++pos;
    }
}

std::string Personal::snapshot() const {
    const bool extended=stopped || manual || !pins.empty() || count>2048;
    std::string out=extended?"PYA2 ":"PYA1 ";
    out+=active?"1":"0";
    if (extended) out+=stopped?" 1":" 0";
    out+="\n";
    for (const auto& b:words) for (const auto& e:b.second) {
        out+=b.first+"\t"+e.first+"\t"+std::to_string(e.second);
        if (extended) out+=isPinned(b.first,e.first)?"\t1":"\t0";
        out+="\n";
    }
    return out+"END "+std::to_string(count)+"\n";
}
bool Personal::restore(const std::string& bytes) {
    if (bytes.size()>byteLimit) return false;
    std::istringstream f(bytes);
    std::string line;
    if (!std::getline(f,line)) return false;
    bool extended=line.compare(0,5,"PYA2 ")==0;
    if (!extended && line!="PYA1 0" && line!="PYA1 1") return false;
    if (extended && (line.size()!=8 || line[6]!=' ')) return false;
    Personal tmp;
    tmp.active=line[5]=='1';
    tmp.stopped=extended && line[7]=='1';
    tmp.generation=generation+1;
    while (std::getline(f,line)) {
        if (line=="END "+std::to_string(tmp.count)) {
            if (tmp.snapshot()!=bytes) return false;
            *this=std::move(tmp);
            return true;
        }
        std::istringstream row(line);
        std::string key,word;
        int score=0,pin=0;
        if (!std::getline(row,key,'\t') || !std::getline(row,word,'\t') ||
            !(row>>score) || (extended && !(row>>pin))) return false;
        if (score==0) {
            if (!extended || tmp.manual>=manualLimit || !phrase(key,word)) return false;
            ++tmp.manual;
        } else if (score<1 || score>15 || !valid(key,word) ||
                   tmp.count-tmp.manual>=capacity) return false;
        if (!tmp.words[key].emplace(word,score).second) return false;
        if (pin && !tmp.pins.emplace(key,word).second) return false;
        ++tmp.count;
    }
    return false;
}
}
