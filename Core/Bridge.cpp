#include "Bridge.h"
#include "Engine.hpp"
#include <utility>

struct PYAEngine {
    explicit PYAEngine(const char* directory):lex(directory) {}
    pya::Lexicon lex;
    pya::Personal personal;
    std::string snapshot;
};
struct PYASession {
    pya::Session input;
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
void pya_enable(PYAEngine* e, bool on) { if (e) e->personal.enable(on); }
void pya_set_fuzzy(PYAEngine* e, bool on) { if (e) e->lex.setFuzzy(on); }
void pya_clear(PYAEngine* e) {
    if (e) { e->personal.clear(); e->snapshot.clear(); }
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
    if (!e || !bytes || !length || length>131072) return false;
    try { return e->personal.restore(std::string(reinterpret_cast<const char*>(bytes),length)); }
    catch (...) { return false; }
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
        s->shift.cancel();
        s->reading.clear();
        s->output.clear();
        if (key>127) { pya_reset(s); return false; }
        if (e->personal.enabled() && (key==' ' || (key>='1' && key<='5')) &&
            !s->input.suggested(s->input.offset()+(key==' '?0:key-'1')))
            s->reading=s->input.raw().substr(0,s->input.selectionLength());
        auto result=s->input.key(char(key),e->lex,&e->personal);
        s->output=std::move(result.commit);
        if (!result.handled || key==27 || key=='\r' || key=='\b' ||
            (!s->output.empty() && !pya_learnable(s))) s->previous={};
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
    if (!s || !e) return false;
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
