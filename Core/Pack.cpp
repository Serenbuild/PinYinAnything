#include "Pack.hpp"
#include "Limits.hpp"
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace pya {
namespace {
constexpr char signature[8]={'P','Y','A','P','A','C','K','2'};
// What one more word costs in a sentence. Longer words get a little back.
constexpr int rarity = 220;
bool letter(char c) { return c>='a' && c<='z'; }
std::uint32_t hash(std::string_view key) {
    std::uint32_t h=2166136261u;
    for (unsigned char c:key) h=(h^c)*16777619u;
    return h^(h>>15);
}

}
struct Source {
    std::string text;
    int weight, path;
    std::vector<std::size_t> cuts;
};
struct Builder {
    std::map<std::string,std::vector<Source>> full, initials, partial, readings, parts;
    struct Assisted { std::string key,text; };
    std::vector<Assisted> assisted;
    std::size_t longest=0;

    // Characters by the pinyin of their components: yu'tian for 畬.
    void split(const std::string& file) {
        std::ifstream input(file);
        std::string line;
        while (std::getline(input,line)) {
            if (line.empty() || line[0]=='#') continue;
            std::istringstream row(line);
            std::string key,text;
            int weight;
            if (!(row>>key>>text>>weight) || weight<1 || weight>250 || text.size()>4) throw std::runtime_error("Invalid component row");
            key.erase(std::remove(key.begin(),key.end(),'\''),key.end());
            if (key.empty() || key.size()>40 || !std::all_of(key.begin(),key.end(),letter)) throw std::runtime_error("Invalid component spelling");
            auto& list=parts[key];
            if (std::none_of(list.begin(),list.end(),[&](const Source& e) { return e.text==text; })) list.push_back({text,weight,0,{}});
        }
        if (!input.eof() || parts.empty()) throw std::runtime_error("Missing components");
    }
    void add(const std::string& spelling,const std::string& text,int weight) {
        std::string key, short_;
        std::vector<std::size_t> cuts;
        for (std::size_t i=0;i<spelling.size();++i) {
            if (spelling[i]=='\'') cuts.push_back(key.size());
            else {
                if (!i || spelling[i-1]=='\'') short_+=spelling[i];
                key+=spelling[i];
            }
        }
        longest=std::max(longest,key.size());
        full[key].push_back({text,weight,weight-rarity+10*int(cuts.size()),cuts});
        readings[text].push_back({key,0,0,{short_.begin(),short_.end()}});
        initials[short_].push_back({text,weight,0,{}});
    }
    void read(const std::string& file,bool words,int assist=0) {
        std::ifstream input(file);
        std::string line, spelling, text;
        std::size_t rows=0;
        int weight=0;
        auto store=[&]() {
            std::string key, short_;
            bool first=true;
            std::vector<std::size_t> cuts;
            for (char c:spelling) {
                if (c=='\'' && !first) {
                    cuts.push_back(key.size());
                    first=true;
                } else if (letter(c)) {
                    key+=c;
                    if (first) short_+=c;
                    first=false;
                } else throw std::runtime_error("Invalid syllable");
            }
            if (first || (words != !cuts.empty())) throw std::runtime_error("Invalid boundary");
            longest=std::max(longest,key.size());
            const int path=assist ? weight-rarity+10*int(cuts.size()) : weight-250;
            full[key].push_back({text,weight,path,cuts});
            if (!words) return;
            // Guessing at typos stays with common words, to keep it quick and apt.
            if (weight>=assist && key.size()<=32) assisted.push_back({key,text});
            // A reading keeps its key as text and its initials as cuts.
            readings[text].push_back({key,0,0,{short_.begin(),short_.end()}});
            // Abbreviations of rare words would swallow English ones such as pdf.
            if (weight>=std::min(assist,85)) initials[short_].push_back({text,weight,0,{}});
        };
        while (std::getline(input,line)) {
            if (line.empty() || line[0]=='#') continue;
            std::istringstream row(line);
            std::string extra;
            if (!(row>>spelling>>text>>weight) || (row>>extra) || weight<1 || weight>250 ||
                spelling.size()>limit || text.size()>255)
                throw std::runtime_error("Invalid dictionary row");
            store();
            // 略 and 虐 are commonly typed as lue and nue as well.
            const auto original=spelling;
            for (std::size_t at=0;(at=spelling.find("ve",at))!=std::string::npos;at+=2) spelling[at]='u';
            if (spelling!=original) store();
            ++rows;
        }
        if (!input.eof() || !rows) throw std::runtime_error("Missing dictionary");
    }
    // Sentences weigh words and characters by how often they are really written.
    // The order of candidates for one spelling keeps its own weights.
    void measure(const std::string& file) {
        std::ifstream input(file);
        std::string line;
        std::size_t rows=0;
        while (std::getline(input,line)) {
            if (line.empty() || line[0]=='#') continue;
            std::istringstream row(line);
            std::string key,text;
            int score;
            if (!(row>>key>>text>>score) || score<1 || score>250) throw std::runtime_error("Invalid frequency row");
            key.erase(std::remove(key.begin(),key.end(),'\''),key.end());
            if (auto it=full.find(key); it!=full.end())
                for (auto& e:it->second) if (e.text==text) {
                    e.path=score-rarity;
                    // Hand-written phrases keep half of the weight they were given.
                    if (!e.cuts.empty())
                        e.path=std::max(score,(score+e.weight)/2)-rarity+10*int(e.cuts.size());
                }
            ++rows;
        }
        if (!input.eof() || !rows) throw std::runtime_error("Missing frequencies");
    }
    // Characters behind an unfinished syllable, such as w, zh or xio.
    void begin(const Shortcuts& extras) {
        auto syllable=[&](const std::string& key) {
            auto it=full.find(key);
            return it!=full.end() && std::any_of(it->second.begin(),it->second.end(),
                [](const Source& e) { return e.cuts.empty(); });
        };
        std::map<std::string,std::map<std::string,int>> found;
        for (const auto& [key,entries]:full) for (const auto& e:entries) if (e.cuts.empty())
            for (std::size_t n=1;n<key.size();++n) {
                auto start=key.substr(0,n);
                if (syllable(start)) continue;
                auto& weight=found[start][e.text];
                weight=std::max(weight,e.weight);
            }
        for (const auto& [start,characters]:found) {
            std::vector<std::pair<int,std::string>> sorted;
            for (const auto& [text,weight]:characters) sorted.emplace_back(-weight,text);
            std::sort(sorted.begin(),sorted.end());
            std::vector<std::string> list;
            // Single letters already have a hand-picked order for their first ten.
            if (auto common=extras.find(start); common!=extras.end())
                for (const auto& text:common->second) if (characters.count(text)) list.push_back(text);
            for (const auto& [weight,text]:sorted) {
                if (list.size()==100) break;
                if (std::find(list.begin(),list.end(),text)==list.end()) list.push_back(text);
            }
            for (auto& text:list) partial[start].push_back({std::move(text),0,0,{}});
        }
    }
};

std::string Pack::build(const std::string& dir) {
    Builder source;
    source.read(dir+"/hanzi.tsv",false);
    source.read(dir+"/words.tsv",true);
    source.read(dir+"/technical.tsv",true);
    source.read(dir+"/everyday.tsv",true);
    source.read(dir+"/lexicon.tsv",true,100);
    source.read(dir+"/idioms.tsv",true,100);
    source.measure(dir+"/frequency.tsv");
    source.split(dir+"/parts.tsv");
    source.begin(shortcuts(dir+"/extras.tsv"));
    return pack(source);
}
std::string Pack::build(const std::vector<const Words*>& lists) {
    // Below everyday words, so a list of names never replaces them.
    Builder source;
    for (const auto* list:lists) for (const auto& [key,word]:*list) source.add(key,word,80);
    return pack(source);
}
std::string Pack::pack(Builder& source) {
    for (auto table:{&source.full,&source.initials,&source.parts}) for (auto& [key,entries]:*table)
        std::stable_sort(entries.begin(),entries.end(),[](const Source& a,const Source& b) { return a.weight>b.weight; });

    std::vector<Word> words;
    std::string pool;
    std::unordered_map<std::string,std::uint32_t> known;
    auto keep=[&](const std::string& value) {
        auto [it,added]=known.emplace(value,std::uint32_t(pool.size()));
        if (added) pool+=value;
        return it->second;
    };
    std::vector<Row> rows[tables];
    std::vector<std::uint32_t> slots[tables];
    std::map<std::pair<std::string,std::string>,std::pair<std::uint32_t,std::uint32_t>> places;
    const decltype(source.full)* lists[tables]={&source.full,&source.initials,&source.partial,&source.readings,&source.parts};
    for (int t=0;t<tables;++t) {
        for (const auto& [key,entries]:*lists[t]) {
            const auto count=entries.size();
            const auto row=std::uint32_t(rows[t].size());
            rows[t].push_back({keep(key),std::uint32_t(key.size()),std::uint32_t(words.size()),std::uint32_t(count)});
            for (std::size_t i=0;i<count;++i) {
                const auto& e=entries[i];
                if (t==full) places[{key,e.text}]={row,std::uint32_t(words.size())};
                words.push_back({keep(e.text),e.cuts.empty() ? 0 : keep(std::string(e.cuts.begin(),e.cuts.end())),
                    std::int16_t(e.weight),std::int16_t(e.path),std::uint8_t(e.text.size()),std::uint8_t(e.cuts.size()),0});
            }
        }
        std::size_t size=1;
        while (size<rows[t].size()*2) size*=2;
        slots[t].resize(size);
        for (std::size_t i=0;i<rows[t].size();++i) {
            const auto& row=rows[t][i];
            auto at=hash({pool.data()+row.key,row.size}) & (size-1);
            while (slots[t][at]) at=(at+1)&(size-1);
            slots[t][at]=std::uint32_t(i+1);
        }
    }
    std::vector<std::uint32_t> assist;
    for (const auto& a:source.assisted) {
        const auto& [row,word]=places.at({a.key,a.text});
        assist.push_back(row);
        assist.push_back(word);
    }
    Header head{};
    std::memcpy(head.magic,signature,sizeof signature);
    head.longest=std::uint32_t(source.longest);
    std::string out(sizeof(Header),'\0');
    auto put=[&](const void* data,std::size_t count,std::size_t width) {
        out.resize((out.size()+7)/8*8);
        Section section{std::uint32_t(out.size()),std::uint32_t(count)};
        out.append(static_cast<const char*>(data),count*width);
        return section;
    };
    head.words=put(words.data(),words.size(),sizeof(Word));
    head.assist=put(assist.data(),assist.size(),sizeof(std::uint32_t));
    for (int t=0;t<tables;++t) {
        head.rows[t]=put(rows[t].data(),rows[t].size(),sizeof(Row));
        head.slots[t]=put(slots[t].data(),slots[t].size(),sizeof(std::uint32_t));
    }
    head.pool=put(pool.data(),pool.size(),1);
    head.bytes=std::uint32_t(out.size());
    std::memcpy(&out[0],&head,sizeof head);
    return out;
}

Pack::~Pack() { if (map_) munmap(map_,bytes_); }
void Pack::open(const std::string& dir) {
    const auto path=dir+"/lexicon.pack";
    const int file=::open(path.c_str(),O_RDONLY|O_CLOEXEC);
    if (file<0) {
        owned_=build(dir);
        base_=owned_.data();
        bytes_=owned_.size();
    } else {
        struct stat info{};
        const bool sized=!fstat(file,&info) && info.st_size>=off_t(sizeof(Header)) && info.st_size<(64<<20);
        void* map=sized ? mmap(nullptr,std::size_t(info.st_size),PROT_READ,MAP_PRIVATE,file,0) : MAP_FAILED;
        ::close(file);
        if (map==MAP_FAILED) throw std::runtime_error("Unreadable dictionary");
        map_=map;
        base_=static_cast<const char*>(map);
        bytes_=std::size_t(info.st_size);
    }
    if (!valid()) throw std::runtime_error("Damaged dictionary");
}
bool Pack::adopt(std::string bytes) {
    owned_=std::move(bytes);
    base_=owned_.data();
    bytes_=owned_.size();
    return bytes_>=sizeof(Header) && valid();
}
// Every offset is checked once, so later reads need no bounds checks.
bool Pack::valid() const {
    const auto& h=header();
    if (std::memcmp(h.magic,signature,sizeof signature) || h.bytes!=bytes_ || !h.longest || h.longest>limit) return false;
    auto inside=[&](const Section& s,std::size_t width) {
        return s.offset>=sizeof(Header) && s.offset%4==0 && s.offset<=bytes_ && s.count<=(bytes_-s.offset)/width;
    };
    if (!inside(h.words,sizeof(Word)) || !inside(h.pool,1) || !inside(h.assist,4) || h.assist.count%2) return false;
    const std::size_t pooled=h.pool.count, total=h.words.count;
    for (std::size_t i=0;i<total;++i) {
        const auto& w=words()[i];
        if (!w.size || w.text>pooled || w.size>pooled-w.text || w.cuts>pooled || w.parts>pooled-w.cuts) return false;
    }
    for (int i=0;i<tables;++i) {
        const auto t=Table(i);
        if (!inside(h.rows[t],sizeof(Row)) || !inside(h.slots[t],4) || (t==full && !h.rows[t].count)) return false;
        const std::size_t size=h.slots[t].count;
        if (!size || (size&(size-1)) || size<=h.rows[t].count) return false;
        for (auto row=rows(t);row!=end(t);++row)
        {
            if (row->key>pooled || row->size>pooled-row->key || !row->count || row->first>total || row->count>total-row->first) return false;
            const auto key=view(row->key,row->size);
            if (key.empty() || (t!=readings && !std::all_of(key.begin(),key.end(),letter))) return false;
            // Syllable boundaries rise and stay inside the spelling.
            if (t==full) for (const auto& e:entries(*row)) {
                std::size_t before=0;
                for (const auto cut:e.cuts) {
                    if (cut<=before || cut>=row->size) return false;
                    before=cut;
                }
            }
        }
        const auto* slot=at<std::uint32_t>(h.slots[t]);
        std::size_t used=0;
        for (std::size_t j=0;j<size;++j) {
            if (slot[j]>h.rows[t].count) return false;
            used+=slot[j]!=0;
        }
        if (used==size) return false; // A full table would never end a search.
    }
    for (std::size_t i=0;i<assists();++i) {
        const std::size_t at=assist()[2*i], word=assist()[2*i+1];
        if (at>=h.rows[full].count) return false;
        const auto& row=rows(full)[at];
        if (word<row.first || word-row.first>=row.count || !words()[word].parts) return false;
    }
    return true;
}
std::size_t Pack::longest() const { return header().longest; }
Pack::Entries Pack::find(Table table,std::string_view key) const {
    const auto& section=header().slots[table];
    const auto* slot=at<std::uint32_t>(section);
    const std::size_t mask=section.count-1;
    for (auto i=hash(key)&mask;slot[i];i=(i+1)&mask) {
        const auto& row=rows(table)[slot[i]-1];
        if (view(row.key,row.size)==key) return entries(row);
    }
    return {};
}
const Pack::Row* Pack::lower(Table table,std::string_view key) const {
    return std::lower_bound(rows(table),end(table),key,[&](const Row& row,std::string_view value) {
        return view(row.key,row.size)<value;
    });
}

Shortcuts shortcuts(const std::string& name) {
    Shortcuts table;
    std::ifstream file(name);
    std::string row;
    while (std::getline(file,row)) {
        std::istringstream fields(row);
        std::string key,value;
        if (!(fields>>key) || !std::all_of(key.begin(),key.end(),letter))
            throw std::runtime_error("Invalid shortcut");
        while (fields>>value) {
            std::replace(value.begin(),value.end(),'_',' ');
            table[key].push_back(value);
        }
    }
    if (!file.eof() || table.empty()) throw std::runtime_error("Missing shortcuts");
    return table;
}
}
