/* The calls from main memory into this bank, in the form that sp_far16 takes. */
#include "../game.h"

void *call_new(void *is_demo)
{
    rules_new((uint8_t)(uint16_t)is_demo);
    return 0;
}

void *call_lost(void) { return (void *)(uint16_t)rules_lost(two); }

void *call_next(void)
{
    rules_next();
    return 0;
}

void *call_go(void)
{
    rules_go();
    return 0;
}
