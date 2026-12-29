#include "Personal.hpp"
#include <sstream>
#include <limits>

namespace pya {
bool Personal::valid(const std::string& key,const std::string& word) {
    if (key.empty() || key.size()>96 || word.empty() || word.size()>48 ||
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
    dropPosition(key,text);
    clearOrder(key);
    pins[key]=text;
    invalidate();
    return true;
}
std::size_t Personal::seed(const std::vector<Pair>& list) {
    if (!active) return 0;
    std::size_t added=0;
    for (const auto& [key,word]:list) {
        if (count-manual>=capacity) break;
        if (!valid(key,word) || words.count(key) || positions.count(key)) continue;
        words[key][word]=1;
        ++count; ++added;
    }
    if (added) invalidate();
    return added;
}
bool Personal::pin(const std::string& key,const std::string& text) {
    auto i=words.find(key);
    if (i==words.end() || !i->second.count(text)) return false;
    clearOrder(key);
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
    dropPosition(key,text);
    i->second.erase(text);
    if (i->second.empty()) words.erase(i);
    --count;
    invalidate();
    return true;
}

bool Personal::note(const std::string& key,const std::string& word) {
    if (!valid(key,word)) return false;
    if (isManual(key,word)) return false;
    if (auto prefs=positions.find(key); prefs!=positions.end()) {
        auto it=prefs->second.find(word);
        if (it!=prefs->second.end() && it->second<0) return false;
    }
    auto bucket=find(key);
    bool known=bucket && bucket->count(word);
    if (!known) {
        // Whole sentences have a small budget of their own.
        if (word.size()>18 && sentences()>=sentenceLimit) {
            auto oldest=words.end();
            std::string text;
            int low=16;
            for (auto i=words.begin();i!=words.end();++i) for (const auto& e:i->second)
                if (e.first.size()>18 && e.second && e.second<low && !isPinned(i->first,e.first)) {
                    oldest=i; text=e.first; low=e.second;
                }
            if (oldest==words.end()) return false;
            oldest->second.erase(text);
            if (oldest->second.empty()) words.erase(oldest);
            --count;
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
    int top=0;
    for (const auto& e:entries) if (e.first!=word) top=std::max(top,e.second);
    score=std::min(15,std::max(score+2,top+1));
    for (auto& e:entries) if (e.first!=word && e.second>1) --e.second;
    return true;
}

bool Personal::confirm(const std::string& key,const std::string& word,Fragment& last,
                       std::size_t caret,double time,bool record) {
    if (!learning() || !valid(key,word) || isManual(key,word)) { last={}; return false; }
    bool changed=record && note(key,word);
    // Only one adjacent pair, never a sliding transcript. Unknown caret disables joining.
    if (caret==std::numeric_limits<std::size_t>::max()) { last={}; return changed; }
    if (last.generation==generation && last.next==caret && time>=last.time &&
        time-last.time<=4 && last.word!=word && word.size()+last.word.size()<=18 &&
        key.size()>word.size()/3 && last.key.size()>last.word.size()/3) {
        // A joined word was never chosen as such. Wait until it repeats.
        const auto joined=last.key+key, text=last.word+word;
        auto bucket=find(joined);
        if ((bucket && bucket->count(text)) || pending.erase({joined,text})) changed=note(joined,text) || changed;
        else {
            if (pending.size()>=128) pending.erase(pending.begin());
            pending.emplace(joined,text);
        }
    }
    last={key,word,caret+word.size()/3,time,generation};
    return changed;
}

void Personal::rank(const std::string& key,std::vector<std::string>& choices,bool existingOnly) const {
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
        if (existingOnly && std::find(choices.begin(),choices.end(),e.second)==choices.end()) continue;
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

namespace {
bool reading(const std::string& key) {
    return !key.empty() && key.size()<=64 && std::all_of(key.begin(),key.end(),[](char c) {
        return (c>='a' && c<='z') || c=='\'' || (c>='A' && c<='Z') || (c>='0' && c<='9');
    });
}
constexpr int maxSlot=8192;
}

void Personal::dropPosition(const std::string& key,const std::string& word) {
    auto it=positions.find(key);
    if (it==positions.end()) return;
    it->second.erase(word);
    if (it->second.empty()) positions.erase(it);
}
void Personal::clearOrder(const std::string& key) {
    auto it=positions.find(key);
    if (it==positions.end()) return;
    auto& slots=it->second;
    for (auto i=slots.begin();i!=slots.end();)
        if (i->second>=0) i=slots.erase(i); else ++i;
    if (slots.empty()) positions.erase(it);
}
bool Personal::withinBudget() const {
    // Reserve enough room for a full learned and manual dictionary.
    std::size_t bytes=0;
    for (const auto& group:positions)
        for (const auto& entry:group.second) {
            bytes+=group.first.size()+entry.first.size()+8;
            if (bytes>96*1024) return false;
        }
    return true;
}
void Personal::arrange(const std::string& key,std::vector<std::string>& choices) const {
    if (!active || positions.empty()) return;
    auto it=positions.find(key);
    if (it==positions.end()) return;
    // Reorder only candidates that still exist. Preference data cannot
    // introduce text, or resurrect a removed phrase or disabled suggestion.
    std::map<int,std::string> ordered;
    auto& slots=it->second;
    choices.erase(std::remove_if(choices.begin(),choices.end(),[&](const auto& word) {
        auto pref=slots.find(word);
        if (pref==slots.end()) return false;
        if (pref->second>=0) ordered.emplace(pref->second,word);
        return true;
    }),choices.end());
    for (const auto& [slot,word]:ordered)
        choices.insert(choices.begin()+std::min(choices.size(),std::size_t(slot)),word);
}
bool Personal::customize(const std::string& key,const std::vector<std::string>& choices,
                         std::size_t source,std::size_t target,std::size_t first,std::size_t width) {
    if (!active || !reading(key) || first>=choices.size() || width>maxSlot ||
        source==target || source<first || target<first) return false;
    auto end=std::min(choices.size(),first+width);
    if (source>=end || target>=end || end>maxSlot) return false;
    std::vector<std::string> page(choices.begin()+first,choices.begin()+end);
    auto word=page[source-first];
    page.erase(page.begin()+(source-first));
    page.insert(page.begin()+(target-first),word);
    auto& slots=positions[key];
    for (auto i=slots.begin();i!=slots.end();) {
        if (i->second>=int(first) && i->second<int(end)) i=slots.erase(i);
        else ++i;
    }
    for (std::size_t i=0;i<page.size();++i) {
        if (!phrase("a",page[i])) return false;
        slots[page[i]]=int(first+i);
    }
    if (first==0 && pins.count(key) && !isPinned(key,page.front())) pins.erase(key);
    invalidate();
    return withinBudget();
}
std::size_t Personal::sentences() const {
    std::size_t n=0;
    for (const auto& b:words) for (const auto& e:b.second) n+=e.second && e.first.size()>18;
    return n;
}
bool Personal::promote(const std::string& key,const std::string& word) {
    auto group=positions.find(key);
    if (!learning() || group==positions.end() || !phrase("a",word) || isPinned(key,word)) return false;
    auto next=group->second;
    int old=maxSlot, lead=pins.count(key)?1:0;
    bool arranged=false;
    if (auto it=next.find(word); it!=next.end()) {
        if (it->second<=lead) return false; // Hidden, or already in front.
        old=it->second;
    }
    for (auto& e:next) {
        if (e.second<0) continue;
        arranged=true;
        if (e.first!=word && e.second>=lead && e.second<old) ++e.second;
        if (e.second>=maxSlot) return false;
    }
    if (!arranged) return false;
    next[word]=lead;
    std::swap(group->second,next);
    if (withinBudget()) return true;
    std::swap(group->second,next);
    return false;
}
bool Personal::dismiss(const std::string& key,const std::string& word,bool builtIn,std::size_t index) {
    if (!active || !reading(key) || !phrase("a",word)) return false;
    // The place on screen can differ from the stored one, in a list for a
    // longer spelling or when some candidates are missing. Trust the stored one.
    int at=int(std::min(index,std::size_t(maxSlot)));
    if (auto group=positions.find(key); group!=positions.end())
        if (auto own=group->second.find(word); own!=group->second.end() && own->second>=0) at=own->second;
    bool removed=erase(key,word);
    if (!builtIn && !removed) return false;
    dropPosition(key,word);
    // Close the gap only if there is one. Two words must never share a place,
    // because such a dictionary could not be loaded again.
    if (auto group=positions.find(key); group!=positions.end()) {
        auto& slots=group->second;
        if (std::none_of(slots.begin(),slots.end(),[=](const auto& e) { return e.second==at; }))
            for (auto& entry:slots) if (entry.second>at) --entry.second;
    }
    if (builtIn) positions[key][word]=-1;
    invalidate();
    return withinBudget();
}
bool Personal::resetPositions(const std::string& key) {
    if (!active || !positions.erase(key)) return false;
    invalidate();
    return true;
}

bool Personal::release(const std::string& key,const std::string& word) {
    auto group=positions.find(key);
    if (!active || group==positions.end() || !group->second.count(word)) return false;
    dropPosition(key,word);
    invalidate();
    return true;
}
std::vector<std::string> Personal::begun(const std::string& typed) const {
    std::vector<std::pair<int,std::string>> found;
    if (active) for (auto it=words.lower_bound(typed);
         it!=words.end() && it->first.compare(0,typed.size(),typed)==0;++it) {
        if (it->first.size()==typed.size() || it->first.size()>typed.size()+4) continue;
        // Weight one marks bundled everyday words the user has not chosen yet.
        for (const auto& e:it->second) if (e.second>1) found.emplace_back(-e.second,e.first);
    }
    std::sort(found.begin(),found.end());
    std::vector<std::string> out;
    for (const auto& e:found) if (out.size()<3 && std::find(out.begin(),out.end(),e.second)==out.end())
        out.push_back(e.second);
    return out;
}

std::string Personal::snapshot() const {
    const bool extended=sentences() || !positions.empty() || stopped || manual || !pins.empty() || count>2048;
    std::string out=sentences()?"PYA4 ":!positions.empty()?"PYA3 ":extended?"PYA2 ":"PYA1 ";
    out+=active?"1":"0";
    if (extended) out+=stopped?" 1":" 0";
    out+="\n";
    for (const auto& b:words) for (const auto& e:b.second) {
        out+=b.first+"\t"+e.first+"\t"+std::to_string(e.second);
        if (extended) out+=isPinned(b.first,e.first)?"\t1":"\t0";
        out+="\n";
    }
    for (const auto& group:positions) for (const auto& e:group.second)
        out+="@"+group.first+"\t"+e.first+"\t"+std::to_string(e.second)+"\n";
    return out+"END "+std::to_string(count)+"\n";
}
bool Personal::restore(const std::string& bytes) {
    if (bytes.size()>byteLimit) return false;
    std::istringstream f(bytes);
    std::string line;
    if (!std::getline(f,line)) return false;
    const bool longer=line.compare(0,5,"PYA4 ")==0;
    bool current=longer || line.compare(0,5,"PYA3 ")==0;
    std::size_t phrases=0;
    bool extended=current || line.compare(0,5,"PYA2 ")==0;
    if (!extended && line!="PYA1 0" && line!="PYA1 1") return false;
    if (extended && (line.size()!=8 || line[6]!=' ')) return false;
    Personal tmp;
    tmp.active=line[5]=='1';
    tmp.stopped=extended && line[7]=='1';
    tmp.generation=generation+1;
    std::set<std::pair<std::string,int>> occupied;
    while (std::getline(f,line)) {
        if (line=="END "+std::to_string(tmp.count)) {
            if (!tmp.withinBudget() || tmp.snapshot()!=bytes) return false;
            *this=std::move(tmp);
            return true;
        }
        std::istringstream row(line);
        std::string key,word;
        int score=0,pin=0;
        if (!std::getline(row,key,'\t') || !std::getline(row,word,'\t') ||
            !(row>>score) || (extended && !(current && !key.empty() && key.front()=='@') && !(row>>pin))) return false;
        if (current && !key.empty() && key.front()=='@') {
            key.erase(0,1);
            if (!reading(key) || !phrase("a",word) || score < -1 || score>=maxSlot ||
                (score>=0 && !occupied.emplace(key,score).second) ||
                (score<0 && tmp.words.count(key) && tmp.words.at(key).count(word)) ||
                !tmp.positions[key].emplace(word,score).second) return false;
            continue;
        }
        if (score==0) {
            if (!extended || tmp.manual>=manualLimit || !phrase(key,word)) return false;
            ++tmp.manual;
        } else if (score<1 || score>15 || !valid(key,word) ||
                   (word.size()>18 && (!longer || ++phrases>sentenceLimit)) ||
                   tmp.count-tmp.manual>=capacity) return false;
        if (!tmp.words[key].emplace(word,score).second) return false;
        if (pin && !tmp.pins.emplace(key,word).second) return false;
        ++tmp.count;
    }
    return false;
}
}
