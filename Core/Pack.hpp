#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace pya {
// The dictionary in one read-only block: sorted keys, hash slots and a string
// pool. The app maps a prebuilt file. Tests build the same bytes from Data.
struct Cuts {
    const unsigned char* data=nullptr;
    std::size_t count=0;
    const unsigned char* begin() const { return data; }
    const unsigned char* end() const { return data+count; }
    bool empty() const { return !count; }
    std::size_t size() const { return count; }
    std::size_t back() const { return data[count-1]; }
};
struct Entry {
    std::string_view text;
    int weight=0;
    int path=0; // Score as one part of a sentence.
    Cuts cuts;  // Syllable boundaries of a phrase, empty for a character.
};
struct Builder;
class Pack {
public:
    enum Table { full, initials, partial, readings, parts, tables };
    struct Word {
        std::uint32_t text, cuts;
        std::int16_t weight, path;
        std::uint8_t size, parts;
        std::uint16_t assisted;
    };
    struct Row { std::uint32_t key, size, first, count; };
    class Entries {
        const Word *first_=nullptr, *last_=nullptr;
        const char* pool_=nullptr;
    public:
        class iterator {
            const Word* at_;
            const char* pool_;
        public:
            iterator(const Word* at,const char* pool):at_(at),pool_(pool) {}
            Entry operator*() const { return read(*at_,pool_); }
            iterator& operator++() { ++at_; return *this; }
            bool operator!=(const iterator& other) const { return at_!=other.at_; }
        };
        Entries()=default;
        Entries(const Word* first,const Word* last,const char* pool):first_(first),last_(last),pool_(pool) {}
        iterator begin() const { return {first_,pool_}; }
        iterator end() const { return {last_,pool_}; }
        bool empty() const { return first_==last_; }
        std::size_t size() const { return std::size_t(last_-first_); }
        Entry operator[](std::size_t i) const { return read(first_[i],pool_); }
    };
    Pack()=default;
    Pack(const Pack&)=delete;
    Pack& operator=(const Pack&)=delete;
    ~Pack();
    // Maps directory/lexicon.pack if it exists, or builds from the text files.
    void open(const std::string& directory);
    static std::string build(const std::string& directory);
    // The same tables for imported words, given as (xi'an, 西安).
    using Words=std::vector<std::pair<std::string,std::string>>;
    static std::string build(const std::vector<const Words*>& lists);
    bool adopt(std::string bytes);
    explicit operator bool() const { return base_; }

    Entries find(Table table,std::string_view key) const;
    std::size_t longest() const;
    // Rows whose keys start with a prefix, in key order.
    template<class Visit> void each(Table table,std::string_view prefix,Visit visit) const {
        for (auto row=lower(table,prefix);row!=end(table);++row) {
            const auto key=view(row->key,row->size);
            if (key.compare(0,prefix.size(),prefix)!=0) break;
            visit(key,entries(*row));
        }
    }
    // Common phrases in dictionary order, as (key, entry), for typo search.
    template<class Visit> void assisted(Visit visit) const {
        const auto* list=assist();
        for (std::size_t i=0;i<assists();++i) {
            const auto& row=rows(full)[list[2*i]];
            visit(view(row.key,row.size),read(words()[list[2*i+1]],pool()));
        }
    }
private:
    static std::string pack(Builder& source);
    static Entry read(const Word& w,const char* pool) {
        return {{pool+w.text,w.size},w.weight,w.path,
                {reinterpret_cast<const unsigned char*>(pool+w.cuts),w.parts}};
    }
    struct Section { std::uint32_t offset, count; };
    struct Header {
        char magic[8];
        std::uint32_t bytes, longest;
        Section words, pool, assist, rows[tables], slots[tables];
    };
    std::string owned_;
    void* map_=nullptr;
    const char* base_=nullptr;
    std::size_t bytes_=0;
    bool valid() const;
    const Header& header() const { return *reinterpret_cast<const Header*>(base_); }
    template<class T> const T* at(const Section& s) const { return reinterpret_cast<const T*>(base_+s.offset); }
    const Word* words() const { return at<Word>(header().words); }
    const char* pool() const { return at<char>(header().pool); }
    const std::uint32_t* assist() const { return at<std::uint32_t>(header().assist); }
    std::size_t assists() const { return header().assist.count/2; }
    const Row* rows(Table t) const { return at<Row>(header().rows[t]); }
    const Row* end(Table t) const { return rows(t)+header().rows[t].count; }
    const Row* lower(Table table,std::string_view key) const;
    std::string_view view(std::uint32_t offset,std::size_t size) const { return {pool()+offset,size}; }
    Entries entries(const Row& row) const { return {words()+row.first,words()+row.first+row.count,pool()}; }
};
// Quick keys and symbols: a spelling followed by its candidates.
using Shortcuts=std::unordered_map<std::string,std::vector<std::string>>;
Shortcuts shortcuts(const std::string& file);
}
