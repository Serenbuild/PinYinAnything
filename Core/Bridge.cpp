#include "Bridge.h"
#include "Engine.hpp"
#include <fstream>
#include <sstream>
#include <utility>
#include <optional>
static_assert(PYA_MAX_BYTES==pya::Personal::byteLimit);

struct PYAEngine {
    explicit PYAEngine(const char* directory):lex(directory),common(std::string(directory)+"/common.tsv") {}
    pya::Lexicon lex;
    std::string common;
    pya::Personal personal;
    std::optional<pya::Personal> staged;
    std::uint64_t epoch=0;
    std::string snapshot;
    void invalidate() { staged.reset(); snapshot.clear(); ++epoch; }
};
struct Pick { std::string reading, word; std::size_t index; };
struct PYASession {
    pya::Session input;
    std::uint64_t epoch=0;
    pya::ShiftTap shift;
    pya::Fragment previous;
    std::string reading, output, prefix;
    std::size_t index=0;
    // Picks mirror the chosen prefixes. They become learnable only once the
    // host has accepted the whole commit.
    std::vector<Pick> picks, ready;
};
namespace {
void track(PYASession* s,const PYAEngine* e) {
    const auto& parts=s->input.segments();
    auto pick=[&](std::string word) {
        if (e->personal.isManual(s->reading,word)) s->reading.clear();
        s->picks.push_back({std::exchange(s->reading,{}),std::move(word),s->index});
    };
    if (!s->output.empty()) {
        if (s->output.size()>=s->prefix.size()) pick(s->output.substr(s->prefix.size()));
        s->ready=std::exchange(s->picks,{});
    } else if (parts.size()>s->picks.size()) pick(parts.back().text);
    else s->picks.resize(parts.size());
    s->reading.clear();
    s->prefix.clear();
    for (const auto& part:parts) s->prefix+=part.text;
}
std::string letters(std::string reading) {
    reading.erase(std::remove(reading.begin(),reading.end(),'\''),reading.end());
    return reading;
}
// Learn what the user chose over the default. Accepting the first candidate
// changes nothing, so it is not stored unless the word is already known.
bool learn(PYASession* s,PYAEngine* e,const Pick& p,std::size_t caret,double time) {
    auto& own=e->personal;
    const auto typed=letters(p.reading);
    if (!own.learning() || !pya::Personal::valid(typed,p.word)) { s->previous={}; return false; }
    // "xi'an" must not make 西安 outrank 先 for "xian".
    if (typed!=p.reading && e->lex.syllable(typed)) { s->previous={}; return false; }
    auto known=[&](const std::string& key) {
        const auto* bucket=own.find(key);
        return bucket && bucket->count(p.word);
    };
    const bool letter=typed.size()==1 && !e->lex.syllable(typed);
    bool changed=p.index && !letter && own.promote(p.reading,p.word);
    const bool full=e->lex.spells(typed,p.word);
    const auto key=full ? typed : e->lex.complete(typed,p.word);
    if (!full && (p.index || known(typed))) changed=own.note(typed,p.word) || changed;
    if (key.empty()) { s->previous={}; return changed; }
    const bool record=known(key) || (p.index &&
        (full || e->lex.lookup(key,&own).front()!=p.word));
    return own.confirm(key,p.word,s->previous,caret,time,record) || changed;
}
std::size_t utf16(const std::string& text) {
    std::size_t n=0;
    for (unsigned char c:text) n+=(c&0xc0)!=0x80 ? (c>=0xf0?2:1) : 0;
    return n;
}
}

PYAEngine* pya_create(const char* path) {
    if (!path) return nullptr;
    try { return new PYAEngine(path); } catch (...) { return nullptr; }
}
void pya_destroy(PYAEngine* engine) { delete engine; }
bool pya_enabled(const PYAEngine* e) { return e && e->personal.enabled(); }
void pya_enable(PYAEngine* e, bool on) { if (e) { e->personal.enable(on); e->invalidate(); } }
void pya_set_fuzzy(PYAEngine* e, bool on) { if (e) e->lex.setFuzzy(on); }
void pya_clear(PYAEngine* e) {
    if (e) { e->personal.clear(); e->invalidate(); }
}
int pya_size(const PYAEngine* e) { return e ? int(e->personal.size()) : 0; }
const char* pya_snapshot(PYAEngine* e) {
    if (!e) return nullptr;
    try {
        e->snapshot=e->personal.snapshot();
        return e->snapshot.c_str();
    } catch (...) { return nullptr; }
}
bool pya_restore(PYAEngine* e, const uint8_t* bytes, size_t length) {
    if (!e || !bytes || !length || length>PYA_MAX_BYTES) return false;
    try {
        if (!e->personal.restore(std::string(reinterpret_cast<const char*>(bytes),length))) return false;
        e->invalidate();
        return true;
    }
    catch (...) { return false; }
}
bool pya_paused(const PYAEngine* e) { return e && e->personal.paused(); }
bool pya_stage_edit(PYAEngine* e,int action,const char* key,const char* text) {
    if (!e) return false;
    e->staged.reset();
    if (!key || !text || !e->personal.enabled()) return false;
    try {
        auto candidate=e->personal;
        bool ok=false;
        switch (action) {
            case PYA_ADD: ok=candidate.add(key,text); break;
            case PYA_PIN: ok=candidate.pin(key,text); break;
            case PYA_UNPIN: ok=candidate.unpin(key,text); break;
            case PYA_FORGET: ok=candidate.erase(key,text); break;
            case PYA_PAUSE: candidate.pause(!candidate.paused()); ok=true; break;
        }
        if (ok) e->staged.emplace(std::move(candidate));
        return ok;
    } catch (...) { return false; }
}
int pya_stage_common(PYAEngine* e) {
    if (!e) return 0;
    e->staged.reset();
    if (!e->personal.enabled()) return 0;
    try {
        std::vector<std::pair<std::string,std::string>> list;
        std::ifstream file(e->common);
        for (std::string line;std::getline(file,line);) {
            if (line.empty() || line.front()=='#') continue;
            std::istringstream row(line);
            std::string key,word;
            if (!(row>>key>>word)) return 0;
            key.erase(std::remove(key.begin(),key.end(),'\''),key.end());
            list.emplace_back(std::move(key),std::move(word));
        }
        auto next=e->personal;
        const auto added=next.seed(list);
        if (added) e->staged.emplace(std::move(next));
        return int(added);
    } catch (...) { return 0; }
}
bool pya_stage_import(PYAEngine* e,const uint8_t* bytes,size_t length) {
    if (!e) return false;
    e->staged.reset();
    if (!bytes || !length || length>PYA_MAX_BYTES || !e->personal.enabled()) return false;
    try {
        pya::Personal candidate;
        if (!candidate.restore(std::string(reinterpret_cast<const char*>(bytes),length))) return false;
        // Backups contain data only. Never let a backup change local privacy choices.
        candidate.enable(e->personal.enabled());
        candidate.pause(e->personal.paused());
        e->staged.emplace(std::move(candidate));
        return true;
    } catch (...) { return false; }
}
const char* pya_staged_snapshot(PYAEngine* e) {
    if (!e || !e->staged) return nullptr;
    try {
        e->snapshot=e->staged->snapshot();
        return e->snapshot.c_str();
    } catch (...) { return nullptr; }
}
void pya_finish_edit(PYAEngine* e,bool commit) {
    if (!e || !e->staged) return;
    if (commit) {
        e->personal=std::move(*e->staged);
        e->invalidate();
    } else {
        e->staged.reset();
        e->snapshot.clear();
    }
}
PYASession* pya_session() {
    try { return new PYASession; } catch (...) { return nullptr; }
}
void pya_release(PYASession* s) { delete s; }
void pya_reset(PYASession* s) {
    if (!s) return;
    s->input.clear();
    s->shift.cancel();
    s->previous={};
    s->reading.clear();
    s->output.clear();
    s->prefix.clear();
    s->picks.clear();
    s->ready.clear();
}
bool pya_shift(PYASession* s,int key,bool down,bool other,double time) {
    return s && s->shift.flags(key,down,other,time);
}
void pya_cancel_shift(PYASession* s) { if (s) s->shift.cancel(); }
bool pya_press(PYASession* s,PYAEngine* e,uint8_t key) {
    if (!s || !e) return false;
    try {
        if (s->epoch!=e->epoch) {
            pya_reset(s);
            s->epoch=e->epoch;
        }
        s->shift.cancel();
        s->reading.clear();
        s->output.clear();
        s->ready.clear();
        if (key>127) { pya_reset(s); return false; }
        if (e->personal.learning() && (key==' ' || (key>='1' && key<='5'))) {
            s->index=s->input.offset()+(key==' '?0:key-'1');
            s->reading=s->input.reading();
        }
        auto result=s->input.key(char(key),e->lex,&e->personal);
        s->output=std::move(result.commit);
        track(s,e);
        if (!result.handled || key==27 || key=='\r' || key=='\b' ||
            (!s->output.empty() && !pya_learnable(s))) s->previous={};
        return result.handled;
    } catch (...) { pya_reset(s); return false; }
}
bool pya_customized(const PYASession* s,const PYAEngine* e) {
    if (!s || !e || s->epoch!=e->epoch) return false;
    try { return e->personal.customized(s->input.reading()); } catch (...) { return false; }
}
bool pya_stage_candidate(PYASession* s,PYAEngine* e,int source,int destination) {
    if (!s || !e) return false;
    e->staged.reset();
    if (!e->personal.enabled() || s->epoch!=e->epoch || s->input.raw().empty()) return false;
    try {
        auto next=e->personal;
        auto key=s->input.reading();
        const auto& list=s->input.choices();
        const auto start=s->input.offset();
        if (destination==PYA_RESET_ORDER) {
            if (!next.resetPositions(key)) return false;
        } else {
            if (source<0 || source>=int(pya::pageSize) || start+source>=list.size()) return false;
            if (destination==PYA_HIDE) {
                const auto& word=list[start+source];
                // Forget private phrases completely. Only keep a hide rule
                // if the independent dictionary could still offer this text.
                auto ordinary=e->lex.lookup(key);
                bool builtin=std::find(ordinary.begin(),ordinary.end(),word)!=ordinary.end();
                auto personal=next.find(key);
                if (!next.dismiss(key,word,builtin || !personal || !personal->count(word),start+source))
                    return false;
            } else if (destination<0 || destination>=int(pya::pageSize) ||
                       !next.customize(key,list,start+source,start+destination,start,pya::pageSize))
                return false;
        }
        e->staged=std::move(next);
        return true;
    } catch (...) { return false; }
}
// Called only by the editing controller, immediately after the disk commit.
// Other sessions keep their old epoch and cannot submit stale candidates.
bool pya_refresh(PYASession* s,PYAEngine* e) {
    if (!s || !e || s->input.raw().empty() || s->epoch+1!=e->epoch) return false;
    try {
        s->input.reload(e->lex,&e->personal);
        s->epoch=e->epoch;
        s->previous={};
        s->shift.cancel();
        s->reading.clear();
        s->output.clear();
        return true;
    } catch (...) { pya_reset(s); return false; }
}
bool pya_pick(PYASession* s,PYAEngine* e,int index) {
    if (!s || !e || s->epoch!=e->epoch || index<0 || index>=int(pya::pageSize)) return false;
    try {
        s->shift.cancel();
        s->reading.clear();
        s->output.clear();
        s->ready.clear();
        if (e->personal.learning()) {
            s->index=s->input.offset()+index;
            s->reading=s->input.reading();
        }
        auto result=s->input.pick(index,e->lex,&e->personal);
        s->output=std::move(result.commit);
        track(s,e);
        if (!s->output.empty() && !pya_learnable(s)) s->previous={};
        return result.handled;
    } catch (...) { pya_reset(s); return false; }
}
const char* pya_raw(const PYASession* s) { return s?s->input.raw().c_str():""; }
const char* pya_prefix(const PYASession* s) { return s?s->prefix.c_str():""; }
int pya_cursor(const PYASession* s) { return s?int(s->input.cursor()):0; }
int pya_selection_length(const PYASession* s) { return s?int(s->input.selectionLength()):0; }
const char* pya_commit(const PYASession* s) { return s?s->output.c_str():""; }
bool pya_learnable(const PYASession* s) {
    return s && std::any_of(s->ready.begin(),s->ready.end(),[](const Pick& p) {
        return pya::Personal::valid(letters(p.reading),p.word);
    });
}
bool pya_confirm(PYASession* s,PYAEngine* e,int64_t caret,double time) {
    if (!s || !e || s->epoch!=e->epoch) return false;
    try {
        s->output.clear();
        bool changed=false;
        auto at=size_t(caret);
        for (const auto& p:std::exchange(s->ready,{})) {
            changed=learn(s,e,p,caret<0?SIZE_MAX:at,time) || changed;
            at+=utf16(p.word);
        }
        return changed;
    } catch (...) { pya_reset(s); return false; }
}
int pya_count(const PYASession* s) { return s?int(s->input.choices().size()):0; }
bool pya_suggested(const PYASession* s,int index) { return s && index>=0 && s->input.suggested(index); }
int pya_offset(const PYASession* s) { return s?int(s->input.offset()):0; }
int pya_page_size() { return int(pya::pageSize); }
int pya_limit() { return int(pya::limit); }
bool pya_at_limit(const PYASession* s) { return s && s->input.length()>=pya::limit; }
const char* pya_candidate(const PYASession* s,int index) {
    if (index<0 || index>=pya_count(s)) return nullptr;
    return s->input.choices()[index].c_str();
}
