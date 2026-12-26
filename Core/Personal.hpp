#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace pya {
// No event taps: accept the down/up pair only if no other key intervenes.
class ShiftTap {
    int armed=-1;
    double start=0;
public:
    void cancel() { armed=-1; }
    bool flags(int key,bool down,bool other,double time) {
        int previous=armed;
        cancel();
        if (other || (key!=56 && key!=60)) return false;
        if (down) {
            if (previous==-1) { armed=key; start=time; }
            else armed=-2;
            return false;
        }
        return previous==key && time>=start && time-start<=0.45;
    }
};

struct Fragment {
    std::string key,word;
    std::size_t next=0;
    double time=0;
    std::uint64_t generation=0;
};

class Personal {
    using Pair=std::pair<std::string,std::string>;
    using Table=std::map<std::string,std::map<std::string,int>>;
    Table words;
    std::set<Pair> pending;
    std::size_t count=0;
    bool active=true;
    std::uint64_t generation=1;
    bool note(const std::string& key,const std::string& word);
public:
    static constexpr std::size_t capacity=2048;
    static bool valid(const std::string& key,const std::string& word);
    bool enabled() const { return active; }
    std::size_t size() const { return count; }
    void enable(bool value) { active=value; pending.clear(); ++generation; }
    void clear() { words.clear(); count=0; enable(active); }
    // The caller supplies confirmed selections only. No document text is read.
    bool confirm(const std::string& key,const std::string& word,Fragment& last,
                 std::size_t caret,double time);
    const std::map<std::string,int>* find(const std::string& key) const;
    void rank(const std::string& key,std::vector<std::string>& choices) const;
    std::string snapshot() const;
    bool restore(const std::string& bytes);
};
}
