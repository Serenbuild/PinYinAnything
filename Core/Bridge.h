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
void pya_clear(PYAEngine*);
int pya_size(const PYAEngine*);
const char* pya_snapshot(PYAEngine*);
bool pya_restore(PYAEngine*, const uint8_t* bytes, size_t length);

PYASession* pya_session(void);
void pya_release(PYASession*);
void pya_reset(PYASession*);
bool pya_shift(PYASession*, int key, bool down, bool other, double time);
void pya_cancel_shift(PYASession*);
bool pya_press(PYASession*, PYAEngine*, uint8_t);
const char* pya_raw(const PYASession*);
int pya_cursor(const PYASession*);
int pya_selection_length(const PYASession*);
const char* pya_commit(const PYASession*);
bool pya_learnable(const PYASession*);
// Call only after the host accepted the commit. Negative caret means unknown.
bool pya_confirm(PYASession*, PYAEngine*, int64_t caret, double time);
int pya_count(const PYASession*);
bool pya_suggested(const PYASession*, int index);
int pya_offset(const PYASession*);
int pya_page_size(void);
int pya_limit(void);
const char* pya_candidate(const PYASession*, int index);
#ifdef __cplusplus
}
#endif
