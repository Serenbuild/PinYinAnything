#pragma once
#include "Context.hpp"
#include "Keys.h"
#include "Limits.hpp"
#include "Pack.hpp"
#include "Cells.hpp"
#include "Modes.hpp"
#include "Spelling.hpp"
#include "Personal.hpp"
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace pya {
using Choices = std::vector<std::string>;
// Default page. Up to maxPage candidates can be shown at once.
inline constexpr std::size_t pageSize = 5, maxPage = 9;
// How much of the typed spelling a candidate uses, and its place among the
// candidates for just that part. Shorter spans leave the rest to be chosen.
struct Span { std::size_t letters, rank; };
struct Hints {
    Choices suggested;
    std::size_t direct = 0; // Leading candidates that are known as a whole.
    bool loose = false;     // The last syllable is unfinished, or a part is unreadable.
};

class Lexicon {
    Pack pack_;
    std::unique_ptr<Pack> cells_; // Imported words, if any.
    template<class Visit> void each(Pack::Table table,std::string_view key,Visit visit) const {
        for (const auto& e:pack_.find(table,key)) visit(e);
        if (cells_) for (const auto& e:cells_->find(table,key)) visit(e);
    }
    std::size_t bundled_=0; // The longest spelling without imported words.
    Spelling spelling_;
    ContextModel context_;
    bool fuzzy_=false;
    std::optional<Entry> entry(std::string_view key,std::string_view text) const;
    std::vector<Entry> finish(const std::string& typed,std::size_t count) const;
    void leading(const std::string& raw,const Personal* personal,Choices& list,
                 std::vector<Span>& spans,Hints& hints) const;
    // extras_ sit near the top. symbols_ keep the end of the first page.
    Shortcuts extras_, symbols_;
    std::unordered_map<std::string,std::string> terms_;
    // English words that also read as pinyin. They never appear inside a sentence.
    std::unordered_set<std::string> alone_;
    std::size_t longest_ = 0;
public:
    bool isTerm(const std::string& raw,const std::string& candidate) const {
        auto it=terms_.find(raw);
        return it!=terms_.end() && it->second==candidate;
    }
    // Whether the key is the complete pinyin of the text, character by character.
    bool spells(const std::string& key,const std::string& text) const;
    // The complete pinyin behind an abbreviation or a misspelling, or empty.
    std::string complete(const std::string& typed,const std::string& text) const;
    bool syllable(std::string_view key) const;
    void setFuzzy(bool enabled) { fuzzy_=enabled; }
    explicit Lexicon(const std::string& dir);
    const Pack& pack() const { return pack_; }
    void setCells(const Cells& cells);
    // Replaced in tests.
    std::time_t (*clock)()=[] { return std::time(nullptr); };
    // Dates, sums and characters by component are not kept or rearranged.
    static bool computed(const std::string& raw) {
        return raw=="rq" || raw=="sj" || raw=="xq" || (raw.size()>1 && (raw[0]=='u' || raw[0]=='v'));
    }
    // Candidates for the whole spelling.
    Choices lookup(const std::string& raw,const Personal* personal=nullptr,
                   Hints* hints=nullptr) const;
    // The same, followed by words and characters for its leading syllables, so
    // paging on always reaches every character.
    Choices offer(const std::string& raw,const Personal* personal,
                  Hints& hints,std::vector<Span>& spans) const;
};

// Keys that turn the page besides - and =.
enum class Paging { standard, commas, brackets };
struct Result {
    bool handled;
    std::string commit;
};
class Session {
public:
    // A chosen prefix stays in the composition until everything is committed,
    // so it can still be turned back into pinyin.
    struct Segment {
        std::string raw, text;
        bool separated;
        bool quoted=false; // Took a quotation mark, given back when undone.
    };
private:
    // Keep just the kind of preceding input, never a copy of a URL or number.
    enum class Context { none, number, literal };
    Context context_ = Context::none;
    Result literal(char suffix, bool more);
    std::string raw_;
    Choices choices_;
    std::vector<Span> spans_;
    Hints hints_;
    std::size_t offset_ = 0, focus_=0, width_=pageSize;
    bool quoted_=false, fresh_=false, plain_=false, quick_=false;
    bool bracket_=false; // An opening bracket waits for its other half.
    Paging paging_=Paging::standard;
    std::string mark(char c);
    std::size_t cursor_=0, selectionLength_=0;
    bool counted_=false; // Began right after a digit, as in 3w or 10k.
    std::vector<Segment> segments_;
    void reopen(const Lexicon& lex,const Personal* personal);
    void refresh(const Lexicon& lex,const Personal* personal,bool moved=false);
    Result select(std::size_t index,const std::string& suffix,const Lexicon& lex,const Personal* personal);
    Result finish(std::string text);
public:
    void clear();
    // Also forgets an open quotation mark, for a new client or document.
    void restart() { clear(); quoted_=fresh_=bracket_=false; }
    // How many candidates a page shows, and whether punctuation stays ASCII.
    void configure(std::size_t width,bool plain,bool quick=false,Paging paging=Paging::standard);
    // The candidate a selection key such as ; stands for, or none.
    std::size_t shortcut(char c) const {
        return quick_ && (c==';' || c=='\'') ? offset_+(c==';' ? 1 : 2) : choices_.size();
    }
    std::string reading() const { return raw_.substr(0,selectionLength_); }
    // The spelling one candidate stands for, and its rank within that spelling.
    std::string reading(std::size_t index) const { return raw_.substr(0,spans_[index].letters); }
    std::size_t rank(std::size_t index) const { return spans_[index].rank; }
    bool whole(std::size_t index) const { return spans_[index].letters==selectionLength_; }
    void reload(const Lexicon& lex,const Personal* personal);
    Result pick(std::size_t index,const Lexicon& lex,const Personal* personal);
    const auto& raw() const { return raw_; }
    // Letters typed so far, including those behind chosen prefixes.
    std::size_t length() const;
    const auto& segments() const { return segments_; }
    const auto& choices() const { return choices_; }
    bool suggested(std::size_t index) const {
        return index<choices_.size() &&
            std::find(hints_.suggested.begin(),hints_.suggested.end(),choices_[index])!=hints_.suggested.end();
    }
    std::size_t offset() const { return offset_; }
    std::size_t width() const { return width_; }
    // The highlighted candidate on this page. Space and punctuation take it.
    std::size_t focus() const { return focus_; }
    std::size_t cursor() const { return cursor_; }
    std::size_t selectionLength() const { return selectionLength_; }
    // Printable ASCII plus \b, \r and ESC. Call clear on focus changes.
    Result key(char ch, const Lexicon& lex,const Personal* personal=nullptr);
};
}
