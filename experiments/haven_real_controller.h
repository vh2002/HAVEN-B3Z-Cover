#ifndef HAVEN_REAL_CONTROLLER_H
#define HAVEN_REAL_CONTROLLER_H
#include "haven_real_travel.h"

#if !defined(HAVEN_HOST_REAL_TRAVEL) && !defined(HAVEN_B3Z_REAL_SHADOW)
#error Real controller is currently a symbolic integration model
#endif

typedef struct {
    hw_arbiter arbiter;
    hp_position position;
    hr_settings settings;
    hr_deadline deadline;
    bool commissioned, fault, target_active;
    uint8_t target;
#ifdef HAVEN_B3Z_AUTO_REFERENCE
    bool reference_queued, reference_followup;
    uint8_t reference_target;
#endif
} hr_controller;

void hrc_init(hr_controller *r, uint32_t now);
bool hrc_commission(hr_controller *r, const hr_settings *s, uint32_t now, uint8_t raw);
bool hrc_reference(hr_controller *r, uint8_t percent, uint8_t raw);
bool hrc_forget_reference(hr_controller *r, uint8_t raw);
void hrc_step(hr_controller *r, uint32_t now, uint8_t raw, hw_cmd command, bool stable);
bool hrc_target(hr_controller *r, uint32_t now, uint8_t raw, uint8_t target);
uint8_t hrc_output(const hr_controller *r);
#endif
