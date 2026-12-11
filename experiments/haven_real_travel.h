#ifndef HAVEN_REAL_TRAVEL_H
#define HAVEN_REAL_TRAVEL_H
#include "haven_position.h"

/* Host-only preparation. Numeric bounds are not motor ratings. */
#define HR_RECORD_SIZE 18u
typedef struct {
    uint32_t up_ms, down_ms, hard_limit_ms;
    bool switch_reverse, motor_reverse;
} hr_settings;

typedef enum { HR_RUNNING, HR_IDLE, HR_TARGET_DUE, HR_LIMIT_DUE } hr_status;
typedef struct {
    uint32_t started, planned_ms, hard_limit_ms;
    bool active;
} hr_deadline;

bool hr_valid(const hr_settings *s);
bool hr_encode(const hr_settings *s, uint8_t record[HR_RECORD_SIZE]);
bool hr_decode(const uint8_t record[HR_RECORD_SIZE], hr_settings *s);
bool hr_begin(hr_deadline *d, const hr_settings *s, uint32_t now, uint32_t planned_ms);
hr_status hr_check(const hr_deadline *d, uint32_t now);
void hr_cancel(hr_deadline *d);
#endif
