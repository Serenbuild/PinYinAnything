#include "Cells.hpp"
#include "Limits.hpp"
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <unordered_map>
#include <unordered_set>

namespace pya {
namespace {
constexpr char header[]="PYC1";
// Bounds-checked little-endian reads from an untrusted file.
struct Bytes {
    const std::string& data;
    std::size_t at=0;
    bool ok=true;
    std::uint32_t number(int size) {
        if (at>data.size() || data.size()-at<std::size_t(size)) { ok=false; return 0; }
        std::uint32_t value=0;
        for (int i=0;i<size;++i) value|=std::uint32_t(static_cast<unsigned char>(data[at+i]))<<(8*i);
        at+=std::size_t(size);
        return value;
    }
    // UTF-16 up to a zero. Anything outside the basic plane becomes '?'.
    std::string text(std::size_t size) {
        if (size%2 || at>data.size() || data.size()-at<size) { ok=false; return {}; }
        std::string out;
        bool ended=false;
        for (std::size_t i=0;i<size;i+=2) {
            const auto c=number(2);
            ended=ended || !c;
            if (ended) continue;
            if (c<0x80) out+=char(c);
            else if (c<0x800) { out+=char(0xc0|c>>6); out+=char(0x80|(c&63)); }
            else if (c>=0xd800 && c<0xe000) out+='?';
            else { out+=char(0xe0|c>>12); out+=char(0x80|(c>>6&63)); out+=char(0x80|(c&63)); }
        }
        return out;
    }
};
bool plain(const std::string& title) {
    return !title.empty() && title.size()<=240 &&
        std::none_of(title.begin(),title.end(),[](unsigned char c) { return c<32 || c==127; });
}
// One known reading per character, and nothing but common Chinese characters.
bool usable(const std::string& key,const std::string& word,const Pack& known) {
    if (word.size()<6 || word.size()>36 || word.size()%3 || key.size()>80) return false;
    std::size_t start=0;
    for (std::size_t i=0;i<word.size();i+=3) {
        const auto end=std::min(key.find('\'',start),key.size());
        if (start>=end || (end==key.size())!=(i+3==word.size())) return false;
        bool found=false;
        const auto character=std::string_view(word).substr(i,3);
        for (const auto& e:known.find(Pack::full,std::string_view(key).substr(start,end-start)))
            found=found || (e.cuts.empty() && e.text==character);
        if (!found) return false;
        start=end+1;
    }
    return true;
}
bool listed(const std::string& key,const std::string& word,const Pack& known) {
    std::string joined=key;
    joined.erase(std::remove(joined.begin(),joined.end(),'\''),joined.end());
    for (const auto& e:known.find(Pack::full,joined)) if (e.text==word) return true;
    return false;
}
}

std::size_t Cells::size() const {
    std::size_t n=0;
    for (const auto& list:lists_) n+=list.words.size();
    return n;
}
bool Cells::import(const std::string& scel,const Pack& known) {
    if (scel.size()<0x1544 || scel.size()>fileLimit || std::memcmp(scel.data(),"\x40\x15\0\0",4) ||
        std::memcmp(scel.data()+5,"CS\x01",3)) return false;
    Bytes in{scel};
    in.at=0x130;
    List list;
    list.title=in.text(0x208);
    if (!plain(list.title)) list.title="未命名词库";
    in.at=0x1540;
    std::unordered_map<std::uint32_t,std::string> syllables;
    const auto count=in.number(4);
    if (!in.ok || !count || count>4096) return false;
    for (std::uint32_t i=0;i<count;++i) {
        const auto id=in.number(2), size=in.number(2);
        auto syllable=in.text(size);
        if (!in.ok) return false;
        if (syllable=="lue" || syllable=="nue") syllable[1]='v';
        syllables[id]=std::move(syllable);
    }
    std::unordered_set<std::string> seen;
    for (const auto& other:lists_) if (other.title!=list.title)
        for (const auto& [key,word]:other.words) seen.insert(key+word);
    const auto room=seen.size();
    // Words follow the table. Newer files end with a list of removed ones.
    while (in.at+4<=scel.size()) {
        const auto same=in.number(2), size=in.number(2);
        if (!same || !size || size%2 || size>128 || scel.size()-in.at<size) break;
        std::string key;
        bool complete=true;
        for (std::uint32_t i=0;i<size;i+=2) {
            const auto it=syllables.find(in.number(2));
            if (it==syllables.end()) { complete=false; continue; }
            if (!key.empty()) key+='\'';
            key+=it->second;
        }
        if (!complete) break;
        for (std::uint32_t i=0;i<same && in.ok;++i) {
            const auto word=in.text(in.number(2));
            const auto extra=in.number(2);
            if (!in.ok || scel.size()-in.at<extra) { in.ok=false; break; }
            in.at+=extra;
            if (!usable(key,word,known) || listed(key,word,known) || !seen.insert(key+word).second) continue;
            list.words.emplace_back(key,word);
        }
        if (!in.ok) return false;
        if (room+list.words.size()>capacity) return false;
    }
    if (list.words.empty()) return false;
    Cells next=*this;
    next.remove(list.title);
    next.lists_.push_back(std::move(list));
    if (next.lists_.size()>50 || next.store().size()>storeLimit) return false;
    *this=std::move(next);
    return true;
}
bool Cells::remove(const std::string& title) {
    const auto it=std::find_if(lists_.begin(),lists_.end(),[&](const List& l) { return l.title==title; });
    if (it==lists_.end()) return false;
    lists_.erase(it);
    return true;
}
std::string Cells::store() const {
    std::string out=std::string(header)+"\n";
    for (const auto& list:lists_) {
        out+="@"+std::to_string(list.words.size())+"\t"+list.title+"\n";
        for (const auto& [key,word]:list.words) out+=key+"\t"+word+"\n";
    }
    return out+"END\n";
}
bool Cells::restore(const std::string& bytes,const Pack& known) {
    if (bytes.size()>storeLimit) return false;
    Cells next;
    std::istringstream in(bytes);
    std::string line;
    if (!std::getline(in,line) || line!=header) return false;
    std::size_t total=0;
    while (std::getline(in,line) && line!="END") {
        const auto tab=line.find('\t');
        if (tab==std::string::npos || tab<2 || tab>7 || line[0]!='@' ||
            !std::all_of(line.begin()+1,line.begin()+long(tab),[](char c) { return c>='0' && c<='9'; })) return false;
        const auto count=std::stoul(line.substr(1,tab-1));
        List list{line.substr(tab+1),{}};
        if (!plain(list.title) || (total+=count)>capacity || !count) return false;
        for (std::size_t i=0;i<count;++i) {
            if (!std::getline(in,line)) return false;
            const auto split=line.find('\t');
            if (split==std::string::npos) return false;
            auto key=line.substr(0,split), word=line.substr(split+1);
            // An update may have learned or dropped a reading since.
            if (usable(key,word,known)) list.words.emplace_back(std::move(key),std::move(word));
            else if (word.size()%3 || key.empty()) return false;
        }
        if (next.lists_.size()==50) return false;
        next.lists_.push_back(std::move(list));
    }
    if (line!="END" || std::getline(in,line)) return false;
    *this=std::move(next);
    return true;
}
}
