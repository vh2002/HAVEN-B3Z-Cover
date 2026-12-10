#ifndef HAVEN_POSITION_H
#define HAVEN_POSITION_H
#include "haven_wall_arbiter.h"

#define HP_MAX_BP 10000u
#define HP_UNKNOWN 255u
typedef struct {
    uint32_t up_ms, down_ms, started;
    uint16_t bp, start_bp;
    hw_cmd moving;
    bool configured, known, started_known;
} hp_position;

/* Pure elapsed-commanded-time estimation; never physical feedback. */
bool hp_init(hp_position *p, uint32_t up_ms, uint32_t down_ms);
bool hp_reference(hp_position *p, uint8_t percent);
void hp_begin(hp_position *p, hw_cmd direction, uint32_t now);
void hp_update(hp_position *p, uint32_t now);
void hp_end(hp_position *p, uint32_t now);
uint8_t hp_percent(const hp_position *p);
bool hp_plan(const hp_position *p, uint8_t target, hw_cmd *direction, uint32_t *duration_ms);
bool hp_reached(const hp_position *p, uint8_t target);
#endif
