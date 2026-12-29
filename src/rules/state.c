/* The state of the game, in main memory: the rules change it and the view reads it. */
#include "rules.h"
#include "act.h"

who_t who[6];
player_t players[2];
uint16_t high_score;
uint8_t turn, extra_given;
uint8_t maze, dots_all, dot_colour, power_colour, door_colour;
uint16_t passes, power_time, power_left_at;
uint8_t mode, caught, touched, pellets_hidden, demo;
uint8_t gone_row, gone_col, gone_power;
uint8_t event_who;
uint16_t event_points;
uint8_t tone_period, tone_cycles;

actor_t actors[4];
uint16_t act_passes, act_note;
uint8_t act_kiss, act_junior, act_bump;
