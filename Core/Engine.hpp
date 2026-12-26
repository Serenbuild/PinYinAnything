#pragma once
#include "Keys.h"
#include "Personal.hpp"
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace pya {
using Choices = std::vector<std::string>;
inline constexpr std::size_t limit = 64;
inline constexpr std::size_t pageSize = 5;

class Lexicon {
    struct Entry {
        std::string text;
        int weight;
        std::vector<std::size_t> cuts;
    };
    using Index = std::unordered_map<std::string, std::vector<Entry>>;
    Index full_, initials_;
    std::unordered_map<std::string,Choices> extras_;
    std::size_t longest_ = 0;
    void read(const std::string& file, bool words);
public:
    explicit Lexicon(const std::string& dir);
    Choices lookup(const std::string& raw,const Personal* personal=nullptr) const;
};

struct Result {
    bool handled;
    std::string commit;
};
class Session {
    // Keep just the kind of preceding input, never a copy of a URL or number.
    enum class Context { none, number, literal };
    Context context_ = Context::none;
    Result literal(char suffix, bool more);
    std::string raw_;
    Choices choices_;
    std::size_t offset_ = 0;
    std::size_t cursor_=0, selectionLength_=0;
    void refresh(const Lexicon& lex,const Personal* personal,bool moved=false);
    Result select(std::string text,const Lexicon& lex,const Personal* personal);
    Result finish(std::string text);
public:
    void clear();
    const auto& raw() const { return raw_; }
    const auto& choices() const { return choices_; }
    std::size_t offset() const { return offset_; }
    std::size_t cursor() const { return cursor_; }
    std::size_t selectionLength() const { return selectionLength_; }
    // Printable ASCII plus \b, \r and ESC. Call clear on focus changes.
    Result key(char ch, const Lexicon& lex,const Personal* personal=nullptr);
};
}
