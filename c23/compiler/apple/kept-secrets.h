// The store for the app's exact:secrets import (LLP 1172.009.000 D5).
#ifndef COMPILER_APPLE_KEPT_SECRETS_H
#define COMPILER_APPLE_KEPT_SECRETS_H
#include "apple.h"
#include "kept-keychain.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_SECRETS
bool kept_secrets_open(struct kept_secrets *out, struct slice *error);
bool kept_secrets_in_directory(struct kept_ops ops, struct slice app, struct slice directory,
                               struct kept_secrets *out, struct slice *error);
#endif
#endif
