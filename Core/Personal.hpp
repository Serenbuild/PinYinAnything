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
    // Zero weight denotes an explicit phrase. Positive scores are learned.
    Table words;
    // Only user edits are stored. A negative position hides a built-in result.
    Table positions;
    void dropPosition(const std::string& key,const std::string& word);
    void clearOrder(const std::string& key);
    bool withinBudget() const;
    std::map<std::string,std::string> pins;
    std::size_t manual=0;
    bool stopped=false;
    void invalidate() { pending.clear(); ++generation; }
    std::set<Pair> pending;
    std::size_t count=0;
    bool active=true;
    std::uint64_t generation=1;
    bool note(const std::string& key,const std::string& word);
public:
    static constexpr std::size_t capacity=4096, manualLimit=512, byteLimit=524288;
    void arrange(const std::string& key,std::vector<std::string>& choices) const;
    bool customize(const std::string& key,const std::vector<std::string>& choices,
                   std::size_t source,std::size_t target,std::size_t first,std::size_t width);
    bool dismiss(const std::string& key,const std::string& word,bool builtIn,std::size_t index);
    bool resetPositions(const std::string& key);
    bool customized(const std::string& key) const { return active && positions.count(key); }
    bool paused() const { return stopped; }
    bool learning() const { return active && !stopped; }
    void pause(bool value) { stopped=value; invalidate(); }
    bool add(const std::string& key,const std::string& text);
    // Lowest learned weight. An existing choice for a spelling always wins.
    std::size_t seed(const std::vector<Pair>& list);
    bool erase(const std::string& key,const std::string& text);
    bool pin(const std::string& key,const std::string& text);
    bool unpin(const std::string& key,const std::string& text);
    bool isPinned(const std::string& key,const std::string& text) const;
    bool isManual(const std::string& key,const std::string& text) const;
    static bool valid(const std::string& key,const std::string& word);
    bool enabled() const { return active; }
    std::size_t size() const { return count; }
    void enable(bool value) { active=value; invalidate(); }
    void clear() { words.clear(); pins.clear(); positions.clear(); count=manual=0; invalidate(); }
    // The caller supplies confirmed selections only. No document text is read.
    bool confirm(const std::string& key,const std::string& word,Fragment& last,
                 std::size_t caret,double time);
    const std::map<std::string,int>* find(const std::string& key) const;
    void rank(const std::string& key,std::vector<std::string>& choices) const;
    std::string snapshot() const;
    bool restore(const std::string& bytes);
};
}
