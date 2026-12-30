#ifndef EXACT_WEB_GAME_ASSERT_H
#define EXACT_WEB_GAME_ASSERT_H
#define assert(condition) ((condition) ? (void)0 : __builtin_trap())
#endif
