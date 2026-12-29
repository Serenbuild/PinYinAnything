#include "Engine.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace pya {
namespace {
struct Path {
    int score;
    std::string text;
    bool endsLatin() const {
        return !text.empty() && static_cast<unsigned char>(text.back())<128;
    }

    Path append(const std::string& value,int delta,bool latin=false) const {
        if (text.empty() || (!latin && !endsLatin())) return {score+delta,text+value};
        return {score+delta,text+" "+value};
    }
};
using Paths = std::vector<Path>;
constexpr std::size_t beam = 8;
bool letter(char c) { return c >= 'a' && c <= 'z'; }
bool capital(char c) { return c>='A' && c<='Z'; }
bool numeric(char c) { return c>='0' && c<='9'; }
// Symbols that end a Chinese word. Identifiers and addresses keep _ and @.
bool symbol(char c) {
    static const std::string symbols="~/\"<>[]{}^$*+%&|#`";
    return c && symbols.find(c)!=std::string::npos;
}
bool namedSegment(const std::string& raw,std::size_t cursor) {
    if (!cursor) return false;
    auto start=raw.rfind('\'',cursor-1);
    return start!=std::string::npos && start+1<cursor && capital(raw[start+1]);
}
bool domainStem(const std::string& raw) {
    // The period has to be committed before the suffix is known. Keep a
    // small local exception list for hosts with valid Chinese readings.
    static const std::unordered_set<std::string> stems={
        "www","localhost","http","https","baidu","taobao","weixin","zhihu","sina",
        "bilibili","douyin","aliyun","jd","sohu","tencent","dingtalk","xiaomi",
        "huawei","meituan","alipay","weibo","qq","youku","tmall","toutiao","gitee"
    };
    return stems.count(raw);
}
void trim(Paths& list, std::size_t count) {
    if (list.size()<=1) return;
    std::stable_sort(list.begin(), list.end(), [](const Path& a, const Path& b) {
        return a.score > b.score;
    });
    // The beam holds at most eight entries. Compact it in place without
    // allocating a hash table or copying strings at every syllable.
    if (count<=beam) {
        auto out=list.begin();
        for (auto it=list.begin(); it!=list.end(); ++it) {
            if (std::any_of(list.begin(),out,[&](const Path& p){ return p.text==it->text; })) continue;
            if (out!=it) *out=std::move(*it);
            if (std::size_t(++out-list.begin())==count) break;
        }
        list.erase(out,list.end());
        return;
    }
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
    read(dir+"/everyday.tsv",true);
    for (auto [name,table]:{std::pair{"/extras.tsv",&extras_},{"/symbols.tsv",&symbols_}}) {
        std::ifstream file(dir+name);
        std::string row;
        while (std::getline(file,row)) {
            std::istringstream fields(row);
            std::string key,value;
            if (!(fields>>key) || !std::all_of(key.begin(),key.end(),letter))
                throw std::runtime_error("Invalid shortcut");
            while (fields>>value) {
                std::replace(value.begin(),value.end(),'_',' ');
                (*table)[key].push_back(value);
            }
        }
        if (!file.eof() || table->empty()) throw std::runtime_error("Missing shortcuts");
    }
    // Index only canonical Latin shortcuts. Keep ambiguous syllables (ai, ci)
    // and punctuation/emoji out of ordinary Chinese segmentation.
    for (const auto& [key,values]:extras_) {
        if (values.empty() || full_.count(key)) continue;
        const auto& word=values.front();
        if (word.empty() || !(letter(word.front()) || capital(word.front())) ||
            !std::all_of(word.begin(),word.end(),[](unsigned char c){return c>=32 && c<127;})) continue;
        terms_.emplace(key,word);
        longest_=std::max(longest_,key.size());
    }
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
        if (words) readings_[text].push_back({key,initials});
        if (words) initials_[initials].push_back({text,weight,{}});
        ++rows;
    }
    if (!input.eof() || !rows) throw std::runtime_error("Missing dictionary");
}

const Lexicon::Entry* Lexicon::entry(const std::string& key,const std::string& text) const {
    auto it=full_.find(key);
    if (it==full_.end()) return nullptr;
    for (const auto& e:it->second) if (e.text==text) return &e;
    return nullptr;
}
bool Lexicon::syllable(const std::string& key) const {
    auto it=full_.find(key);
    return it!=full_.end() && std::any_of(it->second.begin(),it->second.end(),
        [](const Entry& e) { return e.cuts.empty(); });
}
bool Lexicon::spells(const std::string& key,const std::string& text) const {
    if (entry(key,text)) return true;
    std::vector<bool> reached(key.size()+1), next;
    reached[0]=true;
    for (std::size_t i=0;i<text.size();i+=3) {
        next.assign(key.size()+1,false);
        const auto character=text.substr(i,3);
        for (std::size_t at=0;at<key.size();++at) {
            if (!reached[at]) continue;
            for (std::size_t n=1;n<=6 && at+n<=key.size();++n)
                if (!next[at+n] && entry(key.substr(at,n),character)) next[at+n]=true;
        }
        reached.swap(next);
    }
    return reached[key.size()];
}
std::string Lexicon::complete(const std::string& typed,const std::string& text) const {
    auto it=readings_.find(text);
    if (it==readings_.end()) return {};
    for (const auto& r:it->second) if (r.initials==typed) return r.key;
    return it->second.front().key;
}

Choices Lexicon::lookup(const std::string& raw,const Personal* personal,Choices* suggested) const {
    if (suggested) suggested->clear();
    if (raw.empty() || raw.size()>limit) return {};
    std::string key;
    std::vector<std::size_t> cuts;
    bool named=false;
    for (char c: raw) {
        if (capital(c) && !cuts.empty() && cuts.back()==key.size()) named=true;
        if (letter(c) || (named && (capital(c) || numeric(c)))) key+=c;
        else if (c=='\'' && !key.empty() && (cuts.empty() || cuts.back()!=key.size())) {
            cuts.push_back(key.size());
            named=false;
        }
        else return {};
    }
    if (key.empty() || (!cuts.empty() && cuts.back()==key.size())) return {};
    const auto n=key.size();
    // Search all exact syllable and phrase boundaries. Keep full homophone
    // lists for direct matches, but cap alternatives in composed paths.
    std::vector<Paths> paths(n+1);
    paths[0].push_back({0,{}});
    Paths direct;
    Path phrase{-1,{}};
    for (std::size_t i=0; i<n; ++i) {
        auto& src=paths[i];
        if (src.empty()) continue;
        trim(src,beam);
        // A capital after a separator starts an explicitly spelled identifier.
        // Never expand a personal shortcut as a substring of a composition.
        if (capital(key[i])) {
            auto next=std::upper_bound(cuts.begin(),cuts.end(),i);
            auto end=next==cuts.end()?n:*next;
            auto word=key.substr(i,end-i);
            for (const auto& prev:src) paths[end].push_back(prev.append(word,0,true));
            continue;
        }
        for (std::size_t end=i+1; end<=std::min(i+longest_,n); ++end) {
            if (capital(key[end-1])) break;
            const auto segment=key.substr(i,end-i);
            if (segment.size()>=2 && (i || end<n)) {
                auto term=terms_.find(segment);
                if (term!=terms_.end() && std::none_of(cuts.begin(),cuts.end(),
                    [=](auto cut){ return i<cut && cut<end; })) {
                    for (const auto& prev:src)
                        paths[end].push_back(prev.append(term->second,-40,true));
                }
            }
            if (personal && cuts.empty() && !(i==0 && end==n)) {
                if (const auto* learned=personal->find(segment)) {
                    for (const auto& term:*learned) {
                        if (!term.second || term.first.size()<6 || segment.size()<=term.first.size()/3) continue;
                        // A preferred homophone only tips the balance, so context
                        // can still pick the usual word. New words compete like
                        // bundled ones. Misspelled keys never enter a sentence.
                        const auto* known=entry(segment,term.first);
                        if (!known && !spells(segment,term.first)) continue;
                        const int weight=known ? known->weight-250+term.second : 2*term.second-90;
                        for (const auto& prev:src)
                            paths[end].push_back(prev.append(term.first,weight+
                                (prev.endsLatin() ? 0 : context_.score(prev.text,term.first))));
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
                    if (!entry.cuts.empty() && entry.weight>phrase.score)
                        phrase={entry.weight,entry.text};
                    continue;
                }
                if (++used>beam) break;
                for (const auto& prev:src)
                    paths[end].push_back(prev.append(entry.text,entry.weight-250 +
                        (prev.endsLatin() ? 0 : context_.score(prev.text,entry.text))));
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
        // A valid short phrase can share a spelling with a single syllable
        // (xi-an) or a symbol list. Keep one such word on the first page,
        // without disturbing slots 1–4 or the subsequent personal ranking.
        if (phrase.score>=0 && result.size()>pageSize) {
            auto it=std::find(result.begin(),result.end(),phrase.text);
            if (it!=result.end() && it>=result.begin()+pageSize)
                std::rotate(result.begin()+pageSize-1,it,it+1);
        }
        // Keep direct, shortcut and learned candidates stable. A composed
        // sentence retains its first position when there is a plausible typo.
        if ((direct.empty() || fuzzy_) && extra==extras_.end()) {
            auto pos=std::min<std::size_t>(direct.empty()?1:2,result.size());
            for (const auto& word:spelling_.suggest(key,fuzzy_,!direct.empty())) {
                if (std::find(result.begin(),result.end(),word)!=result.end()) continue;
                result.insert(result.begin()+pos++,word);
                if (suggested) suggested->push_back(word);
            }
        }
        if (personal) {
            // Words learned from their full pinyin also lead their initials,
            // behind anything chosen for the initials themselves.
            auto short_=initials_.find(key);
            if (short_!=initials_.end()) {
                std::vector<std::pair<int,std::string>> linked;
                for (const auto& e:short_->second) for (const auto& r:readings_.at(e.text)) {
                    if (r.initials!=key || r.key==key) continue;
                    const auto* learned=personal->find(r.key);
                    if (!learned) continue;
                    auto hit=learned->find(e.text);
                    if (hit!=learned->end() && hit->second>1) linked.emplace_back(-hit->second,e.text);
                }
                std::stable_sort(linked.begin(),linked.end(),[](const auto& a,const auto& b) { return a.first<b.first; });
                std::size_t pos=0;
                for (const auto& e:linked) {
                    auto it=std::find(result.begin()+pos,result.end(),e.second);
                    if (it!=result.end()) { std::rotate(result.begin()+pos,it,it+1); ++pos; }
                }
            }
            const auto lead=key.size()==1 && !result.empty() && !syllable(key) ? result.front() : std::string();
            personal->rank(key,result);
            // One letter and Space is typed blind. Other choices line up behind
            // the default instead of replacing it, unless the user pins one.
            if (!lead.empty() && !personal->isPinned(key,result.front())) {
                auto it=std::find(result.begin(),result.end(),lead);
                std::rotate(result.begin(),it,it+1);
            }
            if (const auto* own=personal->find(key); own && suggested)
                suggested->erase(std::remove_if(suggested->begin(),suggested->end(),
                    [&](const auto& word) { return own->count(word); }),suggested->end());
        }
        // After learning, so a symbol never slides to the next page.
        auto symbols=symbols_.find(key);
        if (symbols!=symbols_.end() && !result.empty()) {
            const auto& marks=symbols->second;
            for (const auto& mark:marks) result.erase(std::remove(result.begin(),result.end(),mark),result.end());
            const auto pos=std::min(result.size(),pageSize-marks.size());
            result.insert(result.begin()+pos,marks.begin(),marks.end());
        }
    } else if (personal) personal->rank(key,result,true);
    if (personal) personal->arrange(raw,result);
    return result;
}

void Session::clear() {
    context_=Context::none;
    counted_=false;
    cursor_=selectionLength_=0;
    std::fill(raw_.begin(),raw_.end(),'\0');
    raw_.clear();
    for (auto& part:segments_) std::fill(part.raw.begin(),part.raw.end(),'\0');
    segments_.clear();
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
    // 3w, 10k and 5g are units, not 我, 看 and 个.
    if (counted_ && raw_.size()==1 && !lex.syllable(raw_)) choices_.clear();
}
std::size_t Session::length() const {
    auto size=raw_.size();
    for (const auto& part:segments_) size+=part.raw.size()+part.separated;
    return size;
}
// Turn the last chosen prefix back into pinyin and offer its candidates again.
void Session::reopen(const Lexicon& lex,const Personal* personal) {
    auto last=std::move(segments_.back());
    segments_.pop_back();
    cursor_=last.raw.size();
    if (last.separated && !raw_.empty()) last.raw+='\'';
    raw_.insert(0,last.raw);
    refresh(lex,personal,true);
}
void Session::reload(const Lexicon& lex,const Personal* personal) {
    const auto page=offset_;
    choices_=lex.lookup(reading(),personal,&suggested_);
    offset_=choices_.empty()?0:std::min(page,((choices_.size()-1)/pageSize)*pageSize);
}
Result Session::pick(std::size_t index,const Lexicon& lex,const Personal* personal) {
    if (index>=pageSize || offset_+index>=choices_.size()) return {false,{}};
    return select(choices_[offset_+index],lex,personal);
}
Result Session::select(std::string text,const Lexicon& lex,const Personal* personal) {
    if (selectionLength_==raw_.size()) return finish(std::move(text));
    auto cut=selectionLength_;
    const bool separated=raw_[cut]=='\'';
    segments_.push_back({raw_.substr(0,cut),std::move(text),separated});
    raw_.erase(0,cut+separated);
    cursor_=raw_.size();
    refresh(lex,personal);
    return {true,{}};
}
Result Session::finish(std::string text) {
    // An empty result cancels the whole composition, chosen prefixes included.
    std::string output;
    if (!text.empty()) for (const auto& part:segments_) output+=part.text;
    output+=text;
    clear();
    return {true,std::move(output)};
}
Result Session::literal(char suffix, bool more) {
    auto value=raw_;
    value.insert(cursor_,1,suffix);
    auto output=finish(std::move(value));
    if (more) context_=Context::literal;
    return output;
}
Result Session::key(char c, const Lexicon& lex,const Personal* personal) {
    const bool digit=numeric(c);
    const bool upper=capital(c);
    const bool printable=c>='!' && c<='~';
    if (raw_.empty()) {
        if (context_==Context::literal && printable && c!=',' && c!=';')
            return {false,{}};
        const bool number=context_==Context::number;
        context_=Context::none;
        counted_=number && letter(c);
        if (digit) {
            context_=Context::number;
            return {false,{}};
        }
        if (number && (c=='.' || c==':')) return {false,{}};
        if (upper || c=='/' || c=='~' || c=='_' || c=='@' || c=='`' || c=='-' || c=='#') {
            context_=Context::literal;
            return {false,{}};
        }
    }
    const bool identifier=(upper && cursor_ && raw_[cursor_-1]=='\'') ||
        ((upper || digit) && namedSegment(raw_,cursor_));
    if (letter(c) || identifier || (c=='\'' && !raw_.empty())) {
        // Never turn a long sentence into raw pinyin. The window shows the limit.
        if (length()>=limit) return {true,{}};
        if ((c=='\'' && (!cursor_ || raw_[cursor_-1]=='\'' ||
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
            else if (c==PYA_KEY_DELETE && cursor_<raw_.size()) raw_.erase(cursor_,1);
            else if (c=='\b' && !segments_.empty()) {
                reopen(lex,personal);
                return {true,{}};
            }
            if (raw_.empty() && !segments_.empty()) reopen(lex,personal);
            else refresh(lex,personal);
            return {true,{}};
        }
        // Custom expansions require intentional selection. Never expand a
        // private phrase just because a URL or a sentence contains its code.
        if (personal && personal->enabled() && offset_<choices_.size() && personal->isManual(
                raw_.substr(0,selectionLength_),choices_[offset_]) &&
            (c=='.' || c==':' || c==',' || c=='!' || c=='?' || c==';' || c=='(' || c==')' || c=='\\' || symbol(c)))
            return literal(c,c=='.' || c==':' || symbol(c));
        const bool latin=!choices_.empty() && !choices_.front().empty()
            && static_cast<unsigned char>(choices_.front()[0])<128
            && choices_.front().find(' ')==std::string::npos;
        // With real Chinese candidates on screen, a key that selects nothing
        // must not replace the composition with its raw spelling.
        const bool chinese=!choices_.empty() && !suggested(offset_) && !latin && !domainStem(raw_);
        // A lone letter before a symbol or a missing slot is code: c++, k8s, p0.
        const bool lone=raw_.size()==1 && segments_.empty();
        // Only the actual built-in on the first page gets literal priority.
        // Manual pins, prefix selection and Chinese-first 'ai' retain 1..5.
        if (!offset_ && !choices_.empty() && cursor_==raw_.size() &&
            (digit || c=='=' || c=='(' || c==')' || c=='\\') &&
            lex.isTerm(raw_,choices_.front()) &&
            !(personal && personal->isManual(raw_,choices_.front())))
            return literal(c,true);
        if (c=='-' && offset_>=pageSize) {
            offset_-=pageSize;
            return {true,{}};
        }
        if (c=='=' && offset_+pageSize<choices_.size()) {
            offset_+=pageSize;
            return {true,{}};
        }
        if ((c=='-' || c=='=') && chinese) return {true,{}};
        if (c==' ' || digit) {
            if (c==' ' || (c>='1' && c<='5')) {
                const auto index=offset_+(c==' '?0:static_cast<std::size_t>(c-'1'));
                if (index<choices_.size()) return select(choices_[index],lex,personal);
            }
            if (chinese && !lone) return {true,{}};
            // No such candidate. Do not discard a space or a version digit.
            return literal(c,digit);
        }
        if ((c=='.' || c==':') && (choices_.empty() || suggested(offset_) || latin ||
                                   domainStem(raw_)))
            return literal(c,true);
        if (chinese && !lone && symbol(c) && selectionLength_==raw_.size())
            return finish(choices_[offset_]+c);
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
