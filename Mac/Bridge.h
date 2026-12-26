#pragma once
#include "../Core/Bridge.h"
#import <Cocoa/Cocoa.h>

NS_ASSUME_NONNULL_BEGIN
NSRect PYAGetCaret(id client);
int64_t PYAGetIndex(id client);
bool PYAInsert(id client, NSString *text);
bool PYASecureInput(void);
NS_ASSUME_NONNULL_END
