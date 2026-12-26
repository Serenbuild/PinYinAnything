#include "Engine.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace pya {
namespace {
struct Path { int score; std::string text; };
using Paths = std::vector<Path>;
constexpr std::size_t beam = 8;
bool letter(char c) { return c >= 'a' && c <= 'z'; }
void trim(Paths& list, std::size_t count) {
    std::stable_sort(list.begin(), list.end(), [](const Path& a, const Path& b) {
        return a.score > b.score;
    });
    std::unordered_set<std::string> seen;
    Paths result;
    for (auto& p : list) {
        if (seen.insert(p.text).second) result.push_back(std::move(p));
        if (result.size() == count) break;
    }
    list.swap(result);
}
}

Lexicon::Lexicon(const std::string& dir) {
    read(dir+"/hanzi.tsv",false);
    read(dir+"/words.tsv",true);
    for (auto index : {&full_, &initials_}) {
        for (auto& pair : *index) {
            auto& entries = pair.second;
            std::stable_sort(entries.begin(), entries.end(), [](const Entry& a,const Entry& b) {
                return a.weight > b.weight;
            });
        }
    }
}

void Lexicon::read(const std::string& file, bool words) {
    std::ifstream input(file);
    std::string line;
    std::size_t rows=0;
    while (std::getline(input,line)) {
        if (line.empty() || line[0]=='#') continue;
        std::istringstream row(line);
        std::string spelling, text, extra;
        int weight;
        if (!(row >> spelling >> text >> weight) || (row >> extra) ||
            weight<1 || weight>250 || spelling.size()>limit || text.size()>limit*4)
            throw std::runtime_error("Invalid dictionary row");
        std::string key, initials;
        bool first=true;
        std::vector<std::size_t> cuts;
        for (char c: spelling) {
            if (c=='\'' && !first) {
                cuts.push_back(key.size());
                first=true;
            } else if (letter(c)) {
                key+=c;
                if (first) initials+=c;
                first=false;
            } else throw std::runtime_error("Invalid syllable");
        }
        if (first || (words != !cuts.empty())) throw std::runtime_error("Invalid boundary");
        longest_ = std::max(longest_,key.size());
        full_[key].push_back({text,weight,cuts});
        if (words) initials_[initials].push_back({text,weight,{}});
        ++rows;
    }
    if (!input.eof() || !rows) throw std::runtime_error("Missing dictionary");
}

Choices Lexicon::lookup(const std::string& raw) const {
    if (raw.empty() || raw.size()>limit) return {};
    std::string key;
    std::vector<std::size_t> cuts;
    for (char c: raw) {
        if (letter(c)) key+=c;
        else if (c=='\'' && !key.empty() && (cuts.empty() || cuts.back()!=key.size()))
            cuts.push_back(key.size());
        else return {};
    }
    if (key.empty() || (!cuts.empty() && cuts.back()==key.size())) return {};
    const auto n=key.size();
    // Search all exact syllable and phrase boundaries. Keep full homophone
    // lists for direct matches, but cap alternatives in composed paths.
    std::vector<Paths> paths(n+1);
    paths[0].push_back({0,{}});
    Paths direct;
    for (std::size_t i=0; i<n; ++i) {
        auto& src=paths[i];
        if (src.empty()) continue;
        trim(src,beam);
        for (std::size_t end=i+1; end<=std::min(i+longest_,n); ++end) {
            const auto it=full_.find(key.substr(i,end-i));
            if (it==full_.end()) continue;
            const bool whole=i==0 && end==n;
            std::size_t used=0;
            for (const auto& entry:it->second) {
                bool allowed=true;
                for (auto cut: cuts) {
                    if (i<cut && cut<end && !std::binary_search(entry.cuts.begin(),entry.cuts.end(),cut-i)) {
                        allowed=false;
                        break;
                    }
                }
                if (!allowed) continue;
                if (whole) {
                    // For "xian" prefer 先. An explicit apostrophe excludes 先.
                    direct.push_back({entry.weight+(entry.cuts.empty()?200:0),entry.text});
                    continue;
                }
                if (++used>beam) break;
                for (const auto& prev:src)
                    paths[end].push_back({prev.score + entry.weight-250,prev.text+entry.text});
            }
        }
    }
    trim(paths[n],20);
    if (cuts.empty()) {
        auto it=initials_.find(key);
        if (it!=initials_.end())
            for (const auto& e:it->second) direct.push_back({e.weight-200,e.text});
    }
    trim(direct,direct.size());
    Choices result;
    std::unordered_set<std::string> seen;
    auto add=[&](const Path& p) {
        if (seen.insert(p.text).second) result.push_back(p.text);
    };
    for (std::size_t i=0;i<std::min<std::size_t>(5,direct.size());++i) add(direct[i]);
    for (auto& p:paths[n]) add(p);
    for (auto& p:direct) add(p);
    return result;
}

void Session::clear() {
    std::fill(raw_.begin(),raw_.end(),'\0');
    raw_.clear();
    choices_.clear();
    offset_=0;
}
void Session::refresh(const Lexicon& lex) {
    offset_=0;
    choices_=lex.lookup(raw_);
}
Result Session::finish(std::string text) {
    clear();
    return {true,std::move(text)};
}
Result Session::key(char c, const Lexicon& lex) {
    if (letter(c) || (c=='\'' && !raw_.empty())) {
        if (raw_.size()<limit && !(c=='\'' && raw_.back()=='\'')) {
            raw_+=c;
            refresh(lex);
        }
        return {true,{}};
    }
    if (!raw_.empty()) {
        if (c==27) return finish({});
        if (c=='\r') return finish(raw_);
        if (c=='\b') {
            raw_.pop_back();
            refresh(lex);
            return {true,{}};
        }
        if (c=='-' || c=='=') {
            if (c=='-' && offset_>=pageSize) offset_-=pageSize;
            if (c=='=' && offset_+pageSize<choices_.size()) offset_+=pageSize;
            return {true,{}};
        }
        if (c==' ' || (c>='0' && c<='9')) {
            auto index=offset_+(c==' '?0:static_cast<std::size_t>(c-'1'));
            if (c==' ' || (c>='1' && c<='5')) {
                if (index<choices_.size()) return finish(choices_[index]);
            }
            return {true,{}};
        }
    }
    const char* punct=nullptr;
    switch (c) {
        case ',': punct="，"; break;
        case '.': punct="。"; break;
        case '?': punct="？"; break;
        case '!': punct="！"; break;
        case ':': punct="："; break;
        case ';': punct="；"; break;
        case '(': punct="（"; break;
        case ')': punct="）"; break;
        case '\\': punct="、"; break;
    }
    if (punct) {
        if (raw_.empty()) return finish(punct);
        if (!choices_.empty()) return finish(choices_[offset_]+punct);
        return {true,{}};
    }
    clear();
    return {false,{}};
}
}
