#pragma once
#include "Context.hpp"
#include "Keys.h"
#include "Spelling.hpp"
#include "Personal.hpp"
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace pya {
using Choices = std::vector<std::string>;
inline constexpr std::size_t limit = 128;
inline constexpr std::size_t pageSize = 5;

class Lexicon {
    struct Entry {
        std::string text;
        int weight;
        std::vector<std::size_t> cuts;
    };
    using Index = std::unordered_map<std::string, std::vector<Entry>>;
    Index full_, initials_;
    Spelling spelling_;
    ContextModel context_;
    bool fuzzy_=false;
    // Full spelling and initials of every bundled phrase, by its text.
    struct Reading { std::string key, initials; };
    std::unordered_map<std::string,std::vector<Reading>> readings_;
    const Entry* entry(const std::string& key,const std::string& text) const;
    // extras_ sit near the top. symbols_ keep the end of the first page.
    std::unordered_map<std::string,Choices> extras_, symbols_;
    std::unordered_map<std::string,std::string> terms_;
    std::size_t longest_ = 0;
    void read(const std::string& file, bool words);
public:
    bool isTerm(const std::string& raw,const std::string& candidate) const {
        auto it=terms_.find(raw);
        return it!=terms_.end() && it->second==candidate;
    }
    // Whether the key is the complete pinyin of the text, character by character.
    bool spells(const std::string& key,const std::string& text) const;
    // The complete pinyin behind an abbreviation or a misspelling, or empty.
    std::string complete(const std::string& typed,const std::string& text) const;
    bool syllable(const std::string& key) const;
    void setFuzzy(bool enabled) { fuzzy_=enabled; }
    explicit Lexicon(const std::string& dir);
    Choices lookup(const std::string& raw,const Personal* personal=nullptr,
                   Choices* suggested=nullptr) const;
};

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
    };
private:
    // Keep just the kind of preceding input, never a copy of a URL or number.
    enum class Context { none, number, literal };
    Context context_ = Context::none;
    Result literal(char suffix, bool more);
    std::string raw_;
    Choices choices_, suggested_;
    std::size_t offset_ = 0;
    std::size_t cursor_=0, selectionLength_=0;
    bool counted_=false; // Began right after a digit, as in 3w or 10k.
    std::vector<Segment> segments_;
    void reopen(const Lexicon& lex,const Personal* personal);
    void refresh(const Lexicon& lex,const Personal* personal,bool moved=false);
    Result select(std::string text,const Lexicon& lex,const Personal* personal);
    Result finish(std::string text);
public:
    void clear();
    std::string reading() const { return raw_.substr(0,selectionLength_); }
    void reload(const Lexicon& lex,const Personal* personal);
    Result pick(std::size_t index,const Lexicon& lex,const Personal* personal);
    const auto& raw() const { return raw_; }
    // Letters typed so far, including those behind chosen prefixes.
    std::size_t length() const;
    const auto& segments() const { return segments_; }
    const auto& choices() const { return choices_; }
    bool suggested(std::size_t index) const {
        return index<choices_.size() &&
            std::find(suggested_.begin(),suggested_.end(),choices_[index])!=suggested_.end();
    }
    std::size_t offset() const { return offset_; }
    std::size_t cursor() const { return cursor_; }
    std::size_t selectionLength() const { return selectionLength_; }
    // Printable ASCII plus \b, \r and ESC. Call clear on focus changes.
    Result key(char ch, const Lexicon& lex,const Personal* personal=nullptr);
};
}
