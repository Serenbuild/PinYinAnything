#include "Engine.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace pya {
namespace {
struct Path {
    int score;
    std::string text;
    bool endsLatin() const {
        return !text.empty() && static_cast<unsigned char>(text.back())<128;
    }

    Path append(std::string_view value,int delta,bool latin=false) const {
        std::string joined;
        joined.reserve(text.size()+1+value.size());
        joined+=text;
        if (!text.empty() && (latin || endsLatin())) joined+=' ';
        joined+=value;
        return {score+delta,std::move(joined)};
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
    pack_.open(dir);
    longest_=bundled_=pack_.longest();
    pack_.assisted([&](std::string_view key,const Entry& e) { spelling_.add(key,e); });
    extras_=shortcuts(dir+"/extras.tsv");
    symbols_=shortcuts(dir+"/symbols.tsv");
    // Index only canonical Latin shortcuts. Keep ambiguous syllables (ai, ci)
    // and punctuation/emoji out of ordinary Chinese segmentation.
    for (const auto& [key,values]:extras_) {
        if (values.empty() || !pack_.find(Pack::full,key).empty()) continue;
        if (values.front()=="=") {
            if (values.size()>1) terms_.emplace(key,values[1]);
            alone_.insert(key);
            continue;
        }
        const auto& word=values.front();
        if (word.empty() || !(letter(word.front()) || capital(word.front())) ||
            !std::all_of(word.begin(),word.end(),[](unsigned char c){return c>=32 && c<127;})) continue;
        terms_.emplace(key,word);
        longest_=std::max(longest_,key.size());
    }
}

void Lexicon::setCells(const Cells& cells) {
    std::vector<const Pack::Words*> lists;
    for (const auto& list:cells.lists()) if (!list.words.empty()) lists.push_back(&list.words);
    std::unique_ptr<Pack> next;
    if (!lists.empty()) {
        next=std::make_unique<Pack>();
        if (!next->adopt(Pack::build(lists))) return;
    }
    cells_=std::move(next);
    longest_=std::max(bundled_,cells_ ? cells_->longest() : 0);
}
// Phrases whose last syllable has begun but is not complete: wom, nih, xiangf.
std::vector<Entry> Lexicon::finish(const std::string& typed,std::size_t count) const {
    struct Found { std::string_view key; Entry entry; };
    std::vector<Found> found;
    for (const auto* pack:{&pack_,static_cast<const Pack*>(cells_.get())})
        if (pack) pack->each(Pack::full,typed,[&](std::string_view key,Pack::Entries entries) {
            if (key.size()>typed.size()) for (const auto& e:entries)
                if (!e.cuts.empty() && e.cuts.back()<typed.size()) found.push_back({key,e});
        });
    count=std::min(count,found.size());
    std::partial_sort(found.begin(),found.begin()+count,found.end(),[](const Found& a,const Found& b) {
        if (a.entry.weight!=b.entry.weight) return a.entry.weight>b.entry.weight;
        return a.key!=b.key ? a.key<b.key : a.entry.text<b.entry.text;
    });
    std::vector<Entry> out;
    for (std::size_t i=0;i<count;++i) out.push_back(found[i].entry);
    return out;
}

std::optional<Entry> Lexicon::entry(std::string_view key,std::string_view text) const {
    for (const auto& e:pack_.find(Pack::full,key)) if (e.text==text) return e;
    if (cells_) for (const auto& e:cells_->find(Pack::full,key)) if (e.text==text) return e;
    return std::nullopt;
}
bool Lexicon::syllable(std::string_view key) const {
    for (const auto& e:pack_.find(Pack::full,key)) if (e.cuts.empty()) return true;
    return false;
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
    // Each reading holds its key as text and its initials in place of cuts.
    auto list=pack_.find(Pack::readings,text);
    if (list.empty() && cells_) list=cells_->find(Pack::readings,text);
    if (list.empty()) return {};
    for (const auto& r:list) if (std::equal(r.cuts.begin(),r.cuts.end(),typed.begin(),typed.end(),
        [](unsigned char a,char b) { return a==static_cast<unsigned char>(b); })) return std::string(r.text);
    return std::string(list[0].text);
}

Choices Lexicon::lookup(const std::string& raw,const Personal* personal,Hints* hints) const {
    auto* suggested=hints ? &hints->suggested : nullptr;
    if (hints) *hints={};
    if (raw.empty() || raw.size()>limit) return {};
    if (raw[0]=='v' && raw.size()>1 && !letter(raw[1])) return figure(raw.substr(1));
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
                if (term!=terms_.end() && !alone_.count(segment) && std::none_of(cuts.begin(),cuts.end(),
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
                        const auto known=entry(segment,term.first);
                        if (!known && !spells(segment,term.first)) continue;
                        const int weight=known ? known->path+term.second : 2*term.second-90;
                        for (const auto& prev:src)
                            paths[end].push_back(prev.append(term.first,weight+
                                (prev.endsLatin() ? 0 : context_.score(prev.text,term.first))));
                    }
                }
            }
            const bool whole=i==0 && end==n;
            std::size_t used=0;
            for (const auto* pack:{&pack_,static_cast<const Pack*>(cells_.get())}) if (pack) for (const auto& entry:pack->find(Pack::full,segment)) {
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
                    direct.push_back({entry.weight+(entry.cuts.empty()?200:0),std::string(entry.text)});
                    if (!entry.cuts.empty() && entry.weight>phrase.score)
                        phrase={entry.weight,std::string(entry.text)};
                    continue;
                }
                if (++used>beam) break;
                for (const auto& prev:src)
                    paths[end].push_back(prev.append(entry.text,entry.path +
                        (prev.endsLatin() ? 0 : context_.score(prev.text,entry.text))));
            }
        }
    }
    const bool unread=paths[n].empty() && direct.empty() && !extras_.count(key);
    auto crosses=[&](std::size_t i) {
        return std::any_of(cuts.begin(),cuts.end(),[=](auto cut) { return cut>i; });
    };
    if (unread && std::none_of(key.begin(),key.end(),[](char c) { return !letter(c); })) {
        // The last syllable is still being typed. Finish it from known words,
        // then from the common characters it can begin.
        for (std::size_t i=0;i<n;++i) {
            auto& src=paths[i];
            if (src.empty() || (n==1) || crosses(i)) continue;
            trim(src,beam);
            const auto tail=key.substr(i);
            auto extend=[&](std::string_view text,int weight) {
                for (const auto& prev:src) paths[n].push_back(prev.append(text,weight+
                    (prev.endsLatin() ? 0 : context_.score(prev.text,text))));
            };
            for (const auto& e:finish(tail,i ? beam : 12)) extend(e.text,e.path);
            if (!i) continue;
            const auto begun=pack_.find(Pack::partial,tail);
            for (std::size_t j=0;j<std::min(beam,begun.size());++j)
                extend(begun[j].text,-170-6*int(j));
        }
        if (hints) hints->loose=true;
    } else if (direct.empty() && cuts.empty()) {
        // wome reads as 我么, but is more likely 我们 without its last letter.
        for (const auto& e:finish(key,3)) paths[n].push_back({e.weight-270,std::string(e.text)});
    }
    // Known words come first. A few composed alternatives are enough, because
    // paging on continues with the characters themselves.
    if (!direct.empty()) {
        // Next to 时间, drop splits such as 实际安 that need more syllables.
        std::size_t longest=0;
        for (const auto& p:direct) longest=std::max(longest,p.text.size());
        auto& list=paths[n];
        list.erase(std::remove_if(list.begin(),list.end(),[=](const Path& p) {
            return p.text.size()>longest && !p.endsLatin(); }),list.end());
    }
    trim(paths[n],direct.empty() ? 10 : 8);
    if (cuts.empty()) {
        for (const auto* pack:{&pack_,static_cast<const Pack*>(cells_.get())}) if (pack) {
            const auto list=pack->find(Pack::initials,key);
            for (std::size_t i=0;i<std::min<std::size_t>(30,list.size());++i)
                direct.push_back({list[i].weight-200,std::string(list[i].text)});
        }
    }
    trim(direct,direct.size());
    if (hints) hints->direct=direct.size();
    Choices result;
    std::unordered_set<std::string> seen;
    auto add=[&](const Path& p) {
        if (seen.insert(p.text).second) result.push_back(p.text);
    };
    for (std::size_t i=0;i<std::min<std::size_t>(5,direct.size());++i) add(direct[i]);
    for (auto& p:paths[n]) add(p);
    for (auto& p:direct) add(p);
    if (cuts.empty()) {
        // A lone w, zh or zho lists its characters behind any abbreviations.
        for (const auto& e:pack_.find(Pack::partial,key)) add({0,std::string(e.text)});
        if (unread && personal && n>=3) {
            std::size_t pos=0;
            for (const auto& text:personal->begun(key)) {
                if (!seen.insert(text).second) result.erase(std::find(result.begin(),result.end(),text));
                result.insert(result.begin()+pos++,text);
            }
        }
        auto extra=extras_.find(key);
        if (extra!=extras_.end()) {
            // A leading + reserves slot one for the ordinary Chinese candidate.
            std::size_t pos=0;
            for (const auto& value:extra->second) {
                if (value=="=") continue; // Whole input only, see alone_.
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
            // mingtain is a slip for 明天 rather than an unfinished 明太你.
            // A word that only lacks its ending, or an extra last letter, is not.
            const auto shorter=key.substr(0,n-1);
            const bool slip=unread && finish(key,1).empty();
            std::size_t front=0;
            for (const auto& word:spelling_.suggest(key,fuzzy_,!direct.empty())) {
                if (slip && !entry(shorter,word)) {
                    if (auto it=std::find(result.begin(),result.end(),word); it!=result.end()) result.erase(it);
                    result.insert(result.begin()+front++,word);
                    pos=std::max(pos,front);
                    if (suggested) suggested->push_back(word);
                    continue;
                }
                if (std::find(result.begin(),result.end(),word)!=result.end()) continue;
                result.insert(result.begin()+pos++,word);
                if (suggested) suggested->push_back(word);
            }
        }
        if (personal) {
            // Words learned from their full pinyin also lead their initials,
            // behind anything chosen for the initials themselves.
            if (const auto list=pack_.find(Pack::initials,key); !list.empty()) {
                std::vector<std::pair<int,std::string>> linked;
                if (!personal->empty()) for (const auto& e:list) {
                    const std::string text(e.text);
                    for (const auto& r:pack_.find(Pack::readings,text)) {
                        if (r.text==key || !std::equal(r.cuts.begin(),r.cuts.end(),key.begin(),key.end())) continue;
                        const auto* learned=personal->find(std::string(r.text));
                        if (!learned) continue;
                        auto hit=learned->find(text);
                        if (hit!=learned->end() && hit->second>1) linked.emplace_back(-hit->second,text);
                    }
                }
                std::stable_sort(linked.begin(),linked.end(),[](const auto& a,const auto& b) { return a.first<b.first; });
                std::size_t pos=0;
                for (const auto& e:linked) {
                    auto it=std::find(result.begin()+pos,result.end(),e.second);
                    if (it!=result.end()) std::rotate(result.begin()+pos,it,it+1);
                    else result.insert(result.begin()+pos,e.second);
                    ++pos;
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
    if (cuts.empty() && computed(key)) {
        // Worked out last, so nothing personal ever depends on them.
        Choices made;
        if (key[0]=='u') {
            for (const auto& e:pack_.find(Pack::parts,std::string_view(key).substr(1))) made.emplace_back(e.text);
        } else if (key[0]!='v') {
            const auto time=clock();
            std::tm now{};
            if (localtime_r(&time,&now)) made=moment(key,now);
        }
        // Behind the usual first choice, and behind English such as usage.
        const bool known=key[0]!='u' || extras_.count(key) || (personal && personal->find(key));
        std::size_t at=known ? std::min<std::size_t>(1,result.size()) : 0;
        for (const auto& text:made) {
            result.erase(std::remove(result.begin()+at,result.end(),text),result.end());
            result.insert(result.begin()+at++,text);
        }
        if (hints && key[0]=='u' && !made.empty() && !known) hints->loose=false;
    }
    return result;
}

void Lexicon::leading(const std::string& raw,const Personal* personal,Choices& list,
                      std::vector<Span>& spans,Hints& hints) const {
    std::string key;
    std::vector<std::size_t> cuts;
    bool named=false;
    for (char c:raw) {
        if (c=='\'') cuts.push_back(key.size());
        else if (letter(c)) key+=c;
        else { named=true; break; }
    }
    const auto n=key.size();
    if (n<2) return;
    auto crossed=[&](std::size_t from,std::size_t to) {
        return std::any_of(cuts.begin(),cuts.end(),[=](auto cut) { return from<cut && cut<to; });
    };
    // Prefer parts that leave readable pinyin behind: fang'an and fan'gan, not fa'ngan.
    std::vector<bool> readable(n+1);
    readable[n]=true;
    for (std::size_t i=n;i-- && !named;) {
        for (std::size_t end=i+1;end<=std::min(n,i+6) && !readable[i];++end)
            readable[i]=readable[end] && !crossed(i,end) &&
                (syllable(key.substr(i,end-i)) || (end==n && !pack_.find(Pack::partial,key.substr(i)).empty()));
    }
    const bool empty=list.empty();
    const bool strict=!named && readable[0];
    std::unordered_set<std::string> seen(list.begin(),list.end());
    std::size_t phrases=0;
    Choices texts;
    std::vector<Span> sizes;
    auto add=[&](std::size_t end,const Choices& words) {
        const auto letters=end+std::count_if(cuts.begin(),cuts.end(),[=](auto cut) { return cut<end; });
        for (std::size_t i=0;i<words.size();++i) if (seen.insert(words[i]).second) {
            texts.push_back(words[i]);
            sizes.push_back({letters,i});
        }
    };
    for (auto end=std::min(longest_,named ? n : n-1);end;--end) {
        if (strict && !readable[end]) continue;
        const auto part=key.substr(0,end);
        Paths known;
        each(Pack::full,part,[&](const Entry& e) {
            if (std::all_of(cuts.begin(),cuts.end(),[&](auto cut) {
                return !cut || cut>=end || std::binary_search(e.cuts.begin(),e.cuts.end(),cut); }))
                known.push_back({e.weight+(e.cuts.empty()?200:0),std::string(e.text)});
        });
        std::stable_sort(known.begin(),known.end(),[](const Path& a,const Path& b) { return a.score>b.score; });
        Choices words;
        for (auto& e:known) words.push_back(std::move(e.text));
        if (personal && !crossed(0,end)) {
            personal->rank(part,words);
            // A private shortcut is only offered for exactly what it stands for.
            words.erase(std::remove_if(words.begin(),words.end(),[&](const auto& word) {
                return personal->isManual(part,word); }),words.end());
            personal->arrange(part,words);
        }
        const auto before=texts.size();
        add(end,words);
        if (!syllable(part)) phrases+=texts.size()-before;
    }
    if (empty) {
        // Nothing reads as a whole. English words stay raw unless they start
        // with a real phrase, as a sentence with a slip near its end does.
        if (!phrases) return;
        hints.loose=true;
        hints.suggested=texts;
    } else if (texts.empty() && !hints.loose && !syllable(key) && static_cast<unsigned char>(list.front()[0])>=128) {
        // Abbreviations such as nhsj have no syllables to split.
        for (auto end=std::min<std::size_t>(n-1,8);end>=2;--end) {
            const auto found=pack_.find(Pack::initials,key.substr(0,end));
            if (found.empty() || crossed(0,end)) continue;
            Choices words;
            for (std::size_t i=0;i<std::min<std::size_t>(30,found.size());++i) words.emplace_back(found[i].text);
            if (personal) {
                personal->rank(key.substr(0,end),words,true);
                personal->arrange(key.substr(0,end),words);
            }
            add(end,words);
        }
        phrases=texts.size();
        const std::size_t head=n>2 && key[1]=='h' && !pack_.find(Pack::partial,key.substr(0,2)).empty() ? 2 : 1;
        if (const auto begun=pack_.find(Pack::partial,key.substr(0,head)); !begun.empty()) {
            Choices words;
            for (const auto& e:begun) words.emplace_back(e.text);
            if (personal) personal->arrange(key.substr(0,head),words);
            add(head,words);
        }
    }
    // Sentences show the front phrase on the first page. Everything else waits
    // behind the candidates that use the whole spelling.
    std::size_t at=list.size(), lift=0;
    if (list.size()>3 && hints.direct<=3 && !extras_.count(key) && !symbols_.count(key)) {
        at=3;
        lift=std::min<std::size_t>(2,phrases);
    }
    list.insert(list.begin()+at,texts.begin(),texts.begin()+lift);
    spans.insert(spans.begin()+at,sizes.begin(),sizes.begin()+lift);
    list.insert(list.end(),texts.begin()+lift,texts.end());
    spans.insert(spans.end(),sizes.begin()+lift,sizes.end());
}
Choices Lexicon::offer(const std::string& raw,const Personal* personal,
                       Hints& hints,std::vector<Span>& spans) const {
    auto list=lookup(raw,personal,&hints);
    spans.clear();
    for (std::size_t i=0;i<list.size();++i) spans.push_back({raw.size(),i});
    if (raw.empty() || raw.size()>limit || !letter(raw[0]) || raw.back()=='\'' ||
        (computed(raw) && (raw[0]=='u' || raw[0]=='v') && !list.empty())) return list;
    leading(raw,personal,list,spans,hints);
    return list;
}

void Session::configure(std::size_t width,bool plain,bool quick,Paging paging) {
    plain_=plain;
    quick_=quick;
    paging_=paging;
    width=std::max(pageSize,std::min(maxPage,width));
    if (width==width_) return;
    width_=width;
    offset_=focus_=0;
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
    spans_.clear();
    hints_={};
    offset_=focus_=0;
}
void Session::refresh(const Lexicon& lex,const Personal* personal,bool moved) {
    offset_=focus_=0;
    // Moving offers a prefix. Editing immediately restores whole-string lookup.
    selectionLength_=moved && cursor_ ? cursor_ : raw_.size();
    if (selectionLength_<raw_.size() && raw_[selectionLength_-1]=='\'') --selectionLength_;
    choices_=lex.offer(reading(),personal,hints_,spans_);
    // 3w, 10k and 5g are units, not 我, 看 and 个.
    if (counted_ && raw_.size()==1 && !lex.syllable(raw_)) {
        choices_.clear();
        spans_.clear();
    }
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
    if (last.quoted) quoted_=!quoted_;
    cursor_=last.raw.size();
    if (last.separated && !raw_.empty()) last.raw+='\'';
    raw_.insert(0,last.raw);
    refresh(lex,personal,true);
}
void Session::reload(const Lexicon& lex,const Personal* personal) {
    const auto page=offset_;
    choices_=lex.offer(reading(),personal,hints_,spans_);
    focus_=0;
    offset_=choices_.empty()?0:std::min(page,((choices_.size()-1)/width_)*width_);
}
Result Session::pick(std::size_t index,const Lexicon& lex,const Personal* personal) {
    if (index>=width_ || offset_+index>=choices_.size()) return {false,{}};
    return select(offset_+index,{},lex,personal);
}
Result Session::select(std::size_t index,const std::string& suffix,const Lexicon& lex,const Personal* personal) {
    auto text=choices_[index]+suffix;
    const auto cut=spans_[index].letters;
    const bool separated=cut<raw_.size() && raw_[cut]=='\'';
    // A trailing separator leaves nothing more to choose.
    if (cut+separated==raw_.size()) return finish(std::move(text));
    segments_.push_back({raw_.substr(0,cut),std::move(text),separated,suffix=="“" || suffix=="”"});
    raw_.erase(0,cut+separated);
    cursor_=raw_.size();
    refresh(lex,personal);
    return {true,{}};
}
Result Session::finish(std::string text) {
    // An empty result cancels the whole composition, chosen prefixes included.
    std::string output;
    for (const auto& part:segments_) {
        if (!text.empty()) output+=part.text;
        else if (part.quoted) quoted_=!quoted_;
    }
    output+=text;
    clear();
    return {true,std::move(output)};
}
// The Chinese form of a punctuation key, or empty if it has none.
std::string Session::mark(char c) {
    if (c=='[' || c==']') bracket_=c=='[';
    if (plain_) return {};
    switch (c) {
        case ',': return "，";
        case '.': return "。";
        case '?': return "？";
        case '!': return "！";
        case ':': return "：";
        case ';': return "；";
        case '(': return "（";
        case ')': return "）";
        case '\\': return "、";
        case '<': return "《";
        case '>': return "》";
        case '[': return "【";
        case ']': return "】";
        case '^': return "……";
        case '_': return "——";
        case '$': return "￥";
        case '"': fresh_=true; quoted_=!quoted_; return quoted_ ? "“" : "”";
    }
    return {};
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
    const bool fresh=std::exchange(fresh_,false);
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
        // Ranges and dates: 3-4天, 1/2, 10~20个.
        if (number && (c=='-' || c=='/' || c=='~')) {
            context_=Context::number;
            return {false,{}};
        }
        // A new line starts with an opening quotation mark again. Deleting
        // the mark just typed takes its turn back.
        if (c=='\r') quoted_=bracket_=false;
        if (c=='\b' && fresh) quoted_=!quoted_;
        if (upper || c=='/' || c=='~' || c=='`' || c=='-' || c=='#') {
            context_=Context::literal;
            return {false,{}};
        }
    }
    const bool identifier=(upper && cursor_ && raw_[cursor_-1]=='\'') ||
        ((upper || digit) && namedSegment(raw_,cursor_));
    // v123, v1+2 and v2026-12-29 are worked out. Letters after v stay as they are.
    const bool sum=!raw_.empty() && raw_[0]=='v' && cursor_==raw_.size() && std::none_of(raw_.begin()+1,raw_.end(),letter);
    if (sum && (digit || c=='(' || (raw_.size()>1 && c && std::string("+-*/).%").find(c)!=std::string::npos))) {
        if (length()>=limit) return {true,{}};
        // A second point makes it a version for certain, so the rest is typed directly.
        if (c=='.' && version(raw_) && raw_.find('.')!=std::string::npos) return literal(c,true);
        raw_+=c;
        ++cursor_;
        refresh(lex,personal);
        return {true,{}};
    }
    // Optional: the second and third candidate without leaving the home row.
    if (const auto at=offset_+(c==';' ? 1 : 2); quick_ && (c==';' || c=='\'') && !raw_.empty() &&
        at<std::min(choices_.size(),offset_+width_) && !suggested(at) && !hints_.loose)
        return select(at,{},lex,personal);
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
            const auto page=offset_;
            if (c==PYA_KEY_PAGE_UP && offset_>=width_) offset_-=width_;
            if (c==PYA_KEY_PAGE_DOWN && offset_+width_<choices_.size()) offset_+=width_;
            if (page!=offset_) focus_=0;
            return {true,{}};
        }
        if (c==PYA_KEY_NEXT || c==PYA_KEY_PREVIOUS) {
            auto at=offset_+focus_;
            if (c==PYA_KEY_NEXT && at+1<choices_.size()) ++at;
            if (c==PYA_KEY_PREVIOUS && at) --at;
            offset_=at/width_*width_;
            focus_=at%width_;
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
        const auto at=offset_+focus_;
        if (sum && raw_.size()>1) {
            if (c=='=') return {true,{}};
            // v2 and v0.3.0 are versions unless another candidate is chosen.
            if (c==' ' && at<choices_.size() && choices_[at]==raw_) return literal(c,false);
        }
        const bool offered=at<choices_.size() && !suggested(at) && !hints_.loose;
        if (offered && static_cast<unsigned char>(choices_.front()[0])>=128) {
            const bool brackets=paging_==Paging::brackets;
            if ((c==',' && paging_==Paging::commas && offset_) || (c=='[' && brackets)) {
                offset_-=std::min(offset_,width_);
                focus_=0;
                return {true,{}};
            }
            if ((c=='.' && paging_==Paging::commas && offset_+width_<choices_.size()) || (c==']' && brackets)) {
                if (offset_+width_<choices_.size()) { offset_+=width_; focus_=0; }
                return {true,{}};
            }
            // One character out of a word: 审 or 计 from 审计.
            const auto& word=choices_[at];
            if ((c=='[' || (c==']' && !bracket_)) && word.size()>=6 && word.size()%3==0 &&
                std::all_of(word.begin(),word.end(),[](unsigned char b) { return b>=128; })) {
                choices_[at]=c=='[' ? word.substr(0,3) : word.substr(word.size()-3);
                return select(at,{},lex,personal);
            }
        }
        // Custom expansions require intentional selection. Never expand a
        // private phrase just because a URL or a sentence contains its code.
        if (personal && personal->enabled() && at<choices_.size() && personal->isManual(
                raw_.substr(0,selectionLength_),choices_[at]) &&
            (c=='.' || c==':' || c==',' || c=='!' || c=='?' || c==';' || c=='(' || c==')' || c=='\\' || c=='_' || symbol(c)))
            return literal(c,c=='.' || c==':' || c=='_' || symbol(c));
        const bool latin=!choices_.empty() && !choices_.front().empty()
            && static_cast<unsigned char>(choices_.front()[0])<128
            && choices_.front().find(' ')==std::string::npos;
        // With real Chinese candidates on screen, a key that selects nothing
        // must not replace the composition with its raw spelling.
        const bool chinese=!choices_.empty() && !suggested(at) && !hints_.loose && !latin && !domainStem(raw_);
        // A lone letter before a symbol or a missing slot is code: c++, k8s, p0.
        const bool lone=raw_.size()==1 && segments_.empty();
        // Only the actual built-in on the first page gets literal priority.
        // Manual pins, prefix selection and Chinese-first 'ai' retain 1..5.
        if (!offset_ && !choices_.empty() && cursor_==raw_.size() &&
            (digit || c=='=' || c=='(' || c==')' || c=='\\') &&
            lex.isTerm(raw_,choices_.front()) &&
            !(personal && personal->isManual(raw_,choices_.front())))
            return literal(c,true);
        if (c=='-' && offset_>=width_) {
            offset_-=width_;
            focus_=0;
            return {true,{}};
        }
        if (c=='=' && offset_+width_<choices_.size()) {
            offset_+=width_;
            focus_=0;
            return {true,{}};
        }
        if ((c=='-' || c=='=') && chinese) return {true,{}};
        if (c==' ' || digit) {
            const auto index=c==' ' ? at : offset_+static_cast<std::size_t>(c-'1');
            if ((c==' ' || (c>='1' && c<'1'+int(width_))) && index<choices_.size())
                return select(index,{},lex,personal);
            if (chinese && !lone) return {true,{}};
            // No such candidate. Do not discard a space or a version digit.
            return literal(c,digit);
        }
        if ((c=='.' || c==':') && (choices_.empty() || suggested(at) || hints_.loose || latin ||
                                   domainStem(raw_)))
            return literal(c,true);
        if (chinese && !lone && (symbol(c) || c=='_')) {
            const auto sign=mark(c);
            return select(at,sign.empty() ? std::string(1,c) : sign,lex,personal);
        }
    }
    const bool sentence=c && std::string(",.?!:;()\\").find(c)!=std::string::npos;
    if (raw_.empty()) {
        if (const auto sign=mark(c); !sign.empty()) return finish(sign);
    } else if (sentence) {
        if (!choices_.empty() && !suggested(offset_+focus_) && !(hints_.loose && (c=='(' || c==')' || c=='\\'))) {
            const auto sign=mark(c);
            return select(offset_+focus_,sign.empty() ? std::string(1,c) : sign,lex,personal);
        }
        return literal(c,false);
    }
    if (!raw_.empty() && printable) return literal(c,true);
    clear();
    return {false,{}};
}
}
