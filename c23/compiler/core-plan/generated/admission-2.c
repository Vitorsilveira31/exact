#include "../core-plan.h"

#if EXACT_NATIVE
// admission.rs:432-470
uint8_t support_native_reader(uint16_t prop) {
    switch (prop) {
    case 57:
    case 252:
    case 58:
    case 230:
    case 39:
    case 111:
    case 228:
    case 210:
    case 62:
    case 314:
    case 315:
    case 316:
    case 366:
        return 1;
    case 40:
    case 254:
    case 300:
    case 332:
    case 333:
    case 334:
    case 335:
    case 336:
    case 337:
    case 338:
    case 339:
    case 340:
    case 341:
        return 2;
    case 265:
        return 8;
    case 61:
    case 72:
    case 266:
        return 16;
    case 68:
    case 279:
    case 69:
    case 70:
    case 45:
    case 46:
    case 47:
        return 32;
    default:
        return 0;
    }
}
#endif
