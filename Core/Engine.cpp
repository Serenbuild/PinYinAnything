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

Lexicon::Lexicon(const std::string& dir) : context_(dir+"/context.tsv") {
    read(dir+"/hanzi.tsv",false);
    read(dir+"/words.tsv",true);
    read(dir+"/technical.tsv",true);
    std::ifstream extras(dir+"/extras.tsv");
    std::string row;
    while (std::getline(extras,row)) {
        std::istringstream fields(row);
        std::string key,value;
        if (!(fields>>key) || !std::all_of(key.begin(),key.end(),letter))
            throw std::runtime_error("Invalid shortcut");
        while (fields>>value) {
            std::replace(value.begin(),value.end(),'_',' ');
            extras_[key].push_back(value);
        }
    }
    if (!extras.eof() || extras_.empty()) throw std::runtime_error("Missing shortcuts");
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
        if (words) spelling_.add(key,text,weight,cuts);
        if (words) initials_[initials].push_back({text,weight,{}});
        ++rows;
    }
    if (!input.eof() || !rows) throw std::runtime_error("Missing dictionary");
}

Choices Lexicon::lookup(const std::string& raw,const Personal* personal,Choices* suggested) const {
    if (suggested) suggested->clear();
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
            const auto segment=key.substr(i,end-i);
            if (personal && cuts.empty() && !(i==0 && end==n)) {
                if (const auto* learned=personal->find(segment)) {
                    for (const auto& term:*learned) {
                        if (!term.second || term.first.size()<6 || segment.size()<=term.first.size()/3) continue;
                        for (const auto& prev:src)
                            paths[end].push_back({prev.score-45+term.second,prev.text+term.first});
                    }
                }
            }
            const auto it=full_.find(segment);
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
                    paths[end].push_back({prev.score + entry.weight-250 + context_.score(prev.text,entry.text),prev.text+entry.text});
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
    if (cuts.empty()) {
        auto extra=extras_.find(key);
        if (extra!=extras_.end()) {
            // A leading + reserves slot one for the ordinary Chinese candidate.
            std::size_t pos=0;
            for (const auto& value:extra->second) {
                if (value=="+") { pos=std::min<std::size_t>(1,result.size()); continue; }
                auto it=std::find(result.begin(),result.end(),value);
                if (it!=result.end()) result.erase(it);
                pos=std::min(pos,result.size());
                result.insert(result.begin()+pos++,value);
            }
        }
        if (personal) personal->rank(key,result);
        // Keep direct, shortcut and learned candidates stable. A composed
        // sentence retains its first position when there is a plausible typo.
        if ((direct.empty() || fuzzy_) && extra==extras_.end() && !(personal && personal->find(key))) {
            auto pos=std::min<std::size_t>(direct.empty()?1:2,result.size());
            for (const auto& word:spelling_.suggest(key,fuzzy_,!direct.empty())) {
                if (std::find(result.begin(),result.end(),word)!=result.end()) continue;
                result.insert(result.begin()+pos++,word);
                if (suggested) suggested->push_back(word);
            }
        }
    }
    return result;
}

void Session::clear() {
    context_=Context::none;
    cursor_=selectionLength_=0;
    std::fill(raw_.begin(),raw_.end(),'\0');
    raw_.clear();
    choices_.clear();
    suggested_.clear();
    offset_=0;
}
void Session::refresh(const Lexicon& lex,const Personal* personal,bool moved) {
    offset_=0;
    // Moving offers a prefix. Editing immediately restores whole-string lookup.
    selectionLength_=moved && cursor_ ? cursor_ : raw_.size();
    if (selectionLength_<raw_.size() && raw_[selectionLength_-1]=='\'') --selectionLength_;
    choices_=lex.lookup(raw_.substr(0,selectionLength_),personal,&suggested_);
}
Result Session::select(std::string text,const Lexicon& lex,const Personal* personal) {
    if (selectionLength_==raw_.size()) return finish(std::move(text));
    auto cut=selectionLength_;
    if (raw_[cut]=='\'') ++cut;
    raw_.erase(0,cut);
    cursor_=raw_.size();
    refresh(lex,personal);
    return {true,std::move(text)};
}
Result Session::finish(std::string text) {
    clear();
    return {true,std::move(text)};
}
Result Session::literal(char suffix, bool more) {
    auto value=raw_;
    value.insert(cursor_,1,suffix);
    auto output=finish(std::move(value));
    if (more) context_=Context::literal;
    return output;
}
Result Session::key(char c, const Lexicon& lex,const Personal* personal) {
    const bool digit=c>='0' && c<='9';
    const bool upper=c>='A' && c<='Z';
    const bool printable=c>='!' && c<='~';
    if (raw_.empty()) {
        if (context_==Context::literal && printable && c!=',' && c!=';')
            return {false,{}};
        const bool number=context_==Context::number;
        context_=Context::none;
        if (digit) {
            context_=Context::number;
            return {false,{}};
        }
        if (number && (c=='.' || c==':')) return {false,{}};
        if (upper) {
            context_=Context::literal;
            return {false,{}};
        }
    }
    if (letter(c) || (c=='\'' && !raw_.empty())) {
        if (raw_.size()>=limit || (c=='\'' && (!cursor_ || raw_[cursor_-1]=='\'' ||
                                               (cursor_<raw_.size() && raw_[cursor_]=='\''))))
            return literal(c,true);
        raw_.insert(cursor_,1,c);
        ++cursor_;
        refresh(lex,personal);
        return {true,{}};
    }
    if (!raw_.empty()) {
        if (c==27) return finish({});
        if (c=='\r') return finish(raw_);
        if (c==PYA_KEY_LEFT || c==PYA_KEY_RIGHT || c==PYA_KEY_HOME || c==PYA_KEY_END) {
            if (c==PYA_KEY_LEFT && cursor_) --cursor_;
            if (c==PYA_KEY_RIGHT && cursor_<raw_.size()) ++cursor_;
            if (c==PYA_KEY_HOME) cursor_=0;
            if (c==PYA_KEY_END) cursor_=raw_.size();
            refresh(lex,personal,true);
            return {true,{}};
        }
        if (c==PYA_KEY_PAGE_UP || c==PYA_KEY_PAGE_DOWN) {
            if (c==PYA_KEY_PAGE_UP && offset_>=pageSize) offset_-=pageSize;
            if (c==PYA_KEY_PAGE_DOWN && offset_+pageSize<choices_.size()) offset_+=pageSize;
            return {true,{}};
        }
        if (c=='\b' || c==PYA_KEY_DELETE) {
            if (c=='\b' && cursor_) raw_.erase(--cursor_,1);
            if (c==PYA_KEY_DELETE && cursor_<raw_.size()) raw_.erase(cursor_,1);
            refresh(lex,personal);
            return {true,{}};
        }
        // Custom expansions require intentional selection. Never expand a
        // private phrase just because a URL or a sentence contains its code.
        if (personal && personal->enabled() && offset_<choices_.size() && personal->isManual(
                raw_.substr(0,selectionLength_),choices_[offset_]) &&
            (c=='.' || c==':' || c==',' || c=='!' || c=='?' || c==';' || c=='(' || c==')' || c=='\\'))
            return literal(c,c=='.' || c==':');
        const bool latin=!choices_.empty() && !choices_.front().empty()
            && static_cast<unsigned char>(choices_.front()[0])<128
            && choices_.front().find(' ')==std::string::npos;
        if (c=='-' && offset_>=pageSize) {
            offset_-=pageSize;
            return {true,{}};
        }
        if (c=='=' && offset_+pageSize<choices_.size()) {
            offset_+=pageSize;
            return {true,{}};
        }
        if (c==' ' || digit) {
            if (c==' ' || (c>='1' && c<='5')) {
                const auto index=offset_+(c==' '?0:static_cast<std::size_t>(c-'1'));
                if (index<choices_.size()) return select(choices_[index],lex,personal);
            }
            // No such candidate. Do not discard a space or a version digit.
            return literal(c,digit);
        }
        if ((c=='.' || c==':') && (choices_.empty() || suggested(offset_) || latin || raw_=="www" ||
                                   raw_=="localhost" || raw_=="http" || raw_=="https"))
            return literal(c,true);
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
        if (!choices_.empty() && !suggested(offset_)) return select(choices_[offset_]+punct,lex,personal);
        return literal(c,false);
    }
    if (!raw_.empty() && printable) return literal(c,true);
    clear();
    return {false,{}};
}
}
