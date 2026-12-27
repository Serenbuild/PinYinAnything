#pragma once
#include "../Core/Bridge.h"
#include "CandidateLayout.h"
#import <Cocoa/Cocoa.h>
#include <fcntl.h>

NS_ASSUME_NONNULL_BEGIN
// Darwin declares openat as variadic. Only expose a fixed, read-only form.
static inline int PYAOpenArchive(int dir, const char *leaf) {
    return openat(dir, leaf, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
}
NSString * _Nullable PYAHostBundleID(id controller);
NSRect PYAGetCaret(id client);
int64_t PYAGetIndex(id client);
bool PYAInsert(id client, NSString *text);
bool PYASecureInput(void);
NS_ASSUME_NONNULL_END
