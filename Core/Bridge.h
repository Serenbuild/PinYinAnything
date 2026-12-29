#pragma once
#include "Keys.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

// Main-thread API. Strings are borrowed until the next mutation of their owner.
// A session is scoped to a single client and never owns the shared lexicon.
typedef struct PYAEngine PYAEngine;
typedef struct PYASession PYASession;
PYAEngine* pya_create(const char* directory);
void pya_destroy(PYAEngine*);
bool pya_enabled(const PYAEngine*);
void pya_enable(PYAEngine*, bool);
void pya_set_fuzzy(PYAEngine*, bool);
// Candidates per page (5 to 9), and ASCII instead of Chinese punctuation.
void pya_set_page(PYAEngine*, int);
void pya_set_plain(PYAEngine*, bool);
// Quick picks the second and third candidate with ; and '. Paging adds
// , and . (1) or [ and ] (2) to - and =.
void pya_set_keys(PYAEngine* engine,bool quick,int paging);
// Imported word lists. Stage a .scel file, or the removal of a list by title.
// Returns what to store, which finish applies once it is on disk.
const char* pya_stage_cells(PYAEngine* engine,const uint8_t* bytes,size_t length,const char* remove);
void pya_finish_cells(PYAEngine* engine,bool commit);
bool pya_restore_cells(PYAEngine* engine,const uint8_t* bytes,size_t length);
int pya_cell_lists(const PYAEngine* engine);
const char* pya_cell_title(const PYAEngine* engine,int index);
int pya_cell_words(const PYAEngine* engine,int index);
void pya_clear(PYAEngine*);
int pya_size(const PYAEngine*);
const char* pya_snapshot(PYAEngine*);
bool pya_restore(PYAEngine*, const uint8_t* bytes, size_t length);

// Edits are staged, persisted as one snapshot, and only then published.
#define PYA_ADD 1
#define PYA_PIN 2
#define PYA_UNPIN 3
#define PYA_FORGET 4
#define PYA_PAUSE 5
#define PYA_RELEASE 6 // Drops one hide or order rule.
#define PYA_MAX_BYTES 589824
bool pya_paused(const PYAEngine*);
bool pya_stage_edit(PYAEngine*, int action, const char* key, const char* text);
// Adds the bundled everyday words, only for spellings without any personal
// entry or manual order. Returns how many were staged, never which.
int pya_stage_common(PYAEngine*);
bool pya_stage_import(PYAEngine*, const uint8_t* bytes, size_t length);
const char* pya_staged_snapshot(PYAEngine*);
void pya_finish_edit(PYAEngine*, bool commit);

PYASession* pya_session(void);
void pya_release(PYASession*);
void pya_reset(PYASession*);
// Also forgets an open quotation mark. Use it when the client changes.
void pya_restart(PYASession*);
bool pya_shift(PYASession*, int key, bool down, bool other, double time);
void pya_cancel_shift(PYASession*);
bool pya_press(PYASession*, PYAEngine*, uint8_t);
#define PYA_HIDE -1
#define PYA_RESET_ORDER -2
bool pya_customized(const PYASession*, const PYAEngine*);
bool pya_stage_candidate(PYASession*, PYAEngine*, int source, int destination);
bool pya_refresh(PYASession*, PYAEngine*);
bool pya_pick(PYASession*, PYAEngine*, int index);
const char* pya_raw(const PYASession*);
// Text already chosen for the front of this composition, not yet committed.
const char* pya_prefix(const PYASession*);
int pya_cursor(const PYASession*);
int pya_selection_length(const PYASession*);
const char* pya_commit(const PYASession*);
bool pya_learnable(const PYASession*);
// Call only after the host accepted the commit. Negative caret means unknown.
bool pya_confirm(PYASession*, PYAEngine*, int64_t caret, double time);
int pya_count(const PYASession*);
bool pya_suggested(const PYASession*, int index);
int pya_offset(const PYASession*);
int pya_page_size(const PYASession*);
// The highlighted candidate on the current page.
int pya_focus(const PYASession*);
// Whether a candidate stands for only the front of the spelling.
bool pya_partial(const PYASession*, int index);
int pya_limit(void);
bool pya_at_limit(const PYASession*);
const char* pya_candidate(const PYASession*, int index);
#ifdef __cplusplus
}
#endif
