/* The sound that goes on while they play: one short tone in each pass, from the
 * original's lists of a period and a number of cycles. */
#include "rules.h"

#define SIREN       0xC8D8      /* 8 tones, again and again */
#define SIREN_END   0xC8E8
#define POWER_LIST  0xC8D8      /* 7 phrases of 7 tones, each 3 times, then the last */
#define POWER_END   0xC93A
#define PHRASE      14
#define EYES_LIST   0xC91E      /* 5 tones, with rests */
#define EYES_END    0xC928

static uint16_t siren_at = SIREN;
static uint16_t power_at, phrase_end;
static uint8_t phrase_times;
static uint16_t eyes_at;
static uint8_t eyes_wait, eyes_rest;
static uint8_t bounce;          /* of the fruit */

void siren_reset(void)
{
    power_at = POWER_LIST;
    phrase_end = POWER_LIST + PHRASE;
    phrase_times = 3;
    eyes_at = EYES_LIST;
    eyes_wait = 2;
}

static void tone(uint16_t at)
{
    tone_period = orig8(at);
    tone_cycles = orig8(at + 1);
}

void siren_pass(void)
{
    tone_cycles = 0;
    if (who[FRUIT].on && ++bounce == 20) {
        bounce = 0;
        tone_period = 0x70;
        tone_cycles = 3;
        return;
    }
    if (mode & M_SILENT)
        return;
    if (mode & M_EYES) {
        if (++eyes_rest < 2 || --eyes_wait)
            return;
        eyes_wait = 2;
        tone(eyes_at);
        tone_cycles += 2;
        eyes_at += 2;
        if (eyes_at == EYES_END) {
            eyes_at = EYES_LIST;
            eyes_rest = 0;
        }
        return;
    }
    if (mode & M_POWER) {
        tone(power_at);
        power_at += 2;
        if (power_at != phrase_end)
            return;
        if (!--phrase_times) {
            phrase_times = 3;
            if (phrase_end != POWER_END) {
                phrase_end += PHRASE;
                return;
            }
        }
        power_at = phrase_end - PHRASE;
        return;
    }
    tone(siren_at);
    siren_at += 2;
    if (siren_at == SIREN_END)
        siren_at = SIREN;
}
