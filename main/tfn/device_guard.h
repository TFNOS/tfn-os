#pragma once

// THE ACCOUNT VAULT OF DEVICE PROTECTION (the public part; the OS part is in main/device_guard.h). A protected build
// (CONFIG_TFN_DEVICE_PROTECTION: a board that its owner built and enrolled) keeps the account text of an app in an
// encrypted vault, and lets only an admin open the setup page of an account. An ordinary build (and each app file of
// the store) has the inline functions below: the setup is open, and the app keeps its accounts in its own storage.
#include <stdbool.h>
#include <stddef.h>
#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif

#if defined(CONFIG_TFN_DEVICE_PROTECTION) && CONFIG_TFN_DEVICE_PROTECTION
// true = this request may change an account (a protected board: only after an admin login)
bool device_guard_setup_allowed(void);
// -2 means an ordinary build (use the app's existing storage). Other negative
// values fail closed. Account text is never returned to a generic file viewer.
int device_guard_accounts_read(char *out, size_t cap);
int device_guard_accounts_write(const char *text, size_t len);
#else
static inline bool device_guard_setup_allowed(void)
{
    return true;
}
static inline int device_guard_accounts_read(char *out, size_t cap)
{
    (void)out;
    (void)cap;
    return -2;
}
static inline int device_guard_accounts_write(const char *text, size_t len)
{
    (void)text;
    (void)len;
    return -2;
}
#endif
