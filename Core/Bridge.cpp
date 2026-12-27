#include "Bridge.h"
#include "Engine.hpp"
#include <utility>
#include <optional>
static_assert(PYA_MAX_BYTES==pya::Personal::byteLimit);

struct PYAEngine {
    explicit PYAEngine(const char* directory):lex(directory) {}
    pya::Lexicon lex;
    pya::Personal personal;
    std::optional<pya::Personal> staged;
    std::uint64_t epoch=0;
    std::string snapshot;
    void invalidate() { staged.reset(); snapshot.clear(); ++epoch; }
};
struct PYASession {
    pya::Session input;
    std::uint64_t epoch=0;
    pya::ShiftTap shift;
    pya::Fragment previous;
    std::string reading, output;
};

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
        if (key>127) { pya_reset(s); return false; }
        if (e->personal.learning() && (key==' ' || (key>='1' && key<='5')) &&
            !s->input.suggested(s->input.offset()+(key==' '?0:key-'1')))
            s->reading=s->input.raw().substr(0,s->input.selectionLength());
        auto result=s->input.key(char(key),e->lex,&e->personal);
        s->output=std::move(result.commit);
        if (!s->reading.empty() && e->personal.isManual(s->reading,s->output)) s->reading.clear();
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
        if (e->personal.learning() && !s->input.suggested(s->input.offset()+index))
            s->reading=s->input.reading();
        auto result=s->input.pick(index,e->lex,&e->personal);
        s->output=std::move(result.commit);
        if (e->personal.isManual(s->reading,s->output)) s->reading.clear();
        if (!pya_learnable(s)) s->previous={};
        return result.handled;
    } catch (...) { pya_reset(s); return false; }
}
const char* pya_raw(const PYASession* s) { return s?s->input.raw().c_str():""; }
int pya_cursor(const PYASession* s) { return s?int(s->input.cursor()):0; }
int pya_selection_length(const PYASession* s) { return s?int(s->input.selectionLength()):0; }
const char* pya_commit(const PYASession* s) { return s?s->output.c_str():""; }
bool pya_learnable(const PYASession* s) {
    return s && pya::Personal::valid(s->reading,s->output);
}
bool pya_confirm(PYASession* s,PYAEngine* e,int64_t caret,double time) {
    if (!s || !e || s->epoch!=e->epoch) return false;
    try {
        auto reading=std::exchange(s->reading,{});
        auto output=std::exchange(s->output,{});
        return e->personal.confirm(reading,output,s->previous,
                                   caret<0?SIZE_MAX:size_t(caret),time);
    } catch (...) { pya_reset(s); return false; }
}
int pya_count(const PYASession* s) { return s?int(s->input.choices().size()):0; }
bool pya_suggested(const PYASession* s,int index) { return s && index>=0 && s->input.suggested(index); }
int pya_offset(const PYASession* s) { return s?int(s->input.offset()):0; }
int pya_page_size() { return int(pya::pageSize); }
int pya_limit() { return int(pya::limit); }
const char* pya_candidate(const PYASession* s,int index) {
    if (index<0 || index>=pya_count(s)) return nullptr;
    return s->input.choices()[index].c_str();
}
