/* Compile-only diagnostic integration. No flash writes or GPIO actions here. */
#include "haven_diag.h"
#include "../../experiments/tuya_gpio_probe_telink.c"

#ifdef HAVEN_B3Z_INPUT_PROBE
#include "hal/gpio.h"
#include "hal/timer.h"
uint8_t               haven_input_levels = 0xff;
uint32_t              haven_input_s1_edges;
uint32_t              haven_input_s2_edges;
static uint8_t        input_map_match;
static uint8_t        input_ready;
static hal_gpio_pin_t s1_pin, s2_pin;
static uint32_t       input_last_sample;
static uint8_t        input_candidate, input_stable_count;
#endif

uint32_t haven_diag_flash_size;
uint8_t  haven_diag_status = 0xff;
uint8_t  haven_diag_values[1 + 2 * HAVEN_DIAG_FIELD_COUNT];

void haven_diag_collect(void) {
    static const char         hex[] = "0123456789ABCDEF";
    struct haven_probe_report report;

    haven_diag_status     = (uint8_t)haven_telink_gpio_probe(&report);
    haven_diag_flash_size = report.flash_size;
#ifdef HAVEN_B3Z_INPUT_PROBE
    input_map_match = haven_diag_status == 0 && report.flash_size == 1048576u &&
                      report.gpio.value[RL1_PIN] == 13 &&
                      report.gpio.value[RL2_PIN] == 11 &&
                      report.gpio.value[RL1_LV] == 1 &&
                      report.gpio.value[RL2_LV] == 1 &&
                      report.gpio.value[I_BT1] == 10 &&
                      report.gpio.value[I_BT2] == 5;
#endif
    haven_diag_values[0] = 2 * HAVEN_DIAG_FIELD_COUNT;
    for (unsigned i = 0; i < HAVEN_DIAG_FIELD_COUNT; i++) {
        int value = report.gpio.value[i];
        haven_diag_values[1 + 2 * i] = value < 0 ? '-' : hex[(unsigned)value >> 4];
        haven_diag_values[2 + 2 * i] = value < 0 ? '-' : hex[(unsigned)value & 15];
    }
}

#ifdef HAVEN_B3Z_INPUT_PROBE
static uint8_t haven_input_read(void) {
    return hal_gpio_read(s1_pin) | (hal_gpio_read(s2_pin) << 1);
}

void haven_input_init(void) {
    if (!input_map_match) return;

    s1_pin = hal_gpio_parse_pin("C2");
    s2_pin = hal_gpio_parse_pin("B5");
    if (s1_pin == HAL_INVALID_PIN || s2_pin == HAL_INVALID_PIN || s1_pin == s2_pin)
        return;

    // Observe only. No internal pull, no output driver and no relay configuration.
    hal_gpio_init(s1_pin, 1, HAL_GPIO_PULL_NONE);
    hal_gpio_init(s2_pin, 1, HAL_GPIO_PULL_NONE);
    input_candidate   = haven_input_read();
    input_last_sample = hal_millis();
    input_ready       = 1;
}

static uint8_t haven_input_required_samples(uint8_t raw) {
#ifdef HAVEN_B3Z_TIMING_BENCH
    // Stronger release filter; retain prompt response to valid presses.
    if (raw == 3u) return 4;
#else
    (void)raw;
#endif
    return 3;
}

void haven_input_poll(void) {
    if (!input_ready || (uint32_t)(hal_millis() - input_last_sample) < 20u)
        return;

    input_last_sample = hal_millis();
    uint8_t sample = haven_input_read();
    if (sample != input_candidate) {
        input_candidate    = sample;
        input_stable_count = 1;
        return;
    }
    uint8_t required = haven_input_required_samples(sample);
    if (input_stable_count < required) input_stable_count++;
    if (input_stable_count < required || sample == haven_input_levels) return;

    if (haven_input_levels != 0xff) {
        uint8_t changed = sample ^ haven_input_levels;
        if (changed & 1u) haven_input_s1_edges++;
        if (changed & 2u) haven_input_s2_edges++;
    }
    haven_input_levels = sample;
}

#endif

#ifdef HAVEN_B3Z_WALL_BENCH
uint8_t haven_input_raw_levels(void) {
    return input_ready ? haven_input_read() : 0xff;
}

bool haven_input_confirmed(uint8_t raw) {
    return input_ready && raw <= 3 && raw == input_candidate &&
           raw == haven_input_levels && input_stable_count >= haven_input_required_samples(raw);
}

#include "../../experiments/haven_wall_arbiter.c"
#ifdef HAVEN_B3Z_REAL_SHADOW
#include "../../experiments/haven_position.c"
#include "../../experiments/haven_real_travel.c"
#include "../../experiments/haven_real_controller.c"
#ifdef HAVEN_B3Z_REAL_PERSIST
#include "../../experiments/haven_real_output.c"
#endif
#include "../../experiments/haven_real_shadow.c"
#else
#ifdef HAVEN_B3Z_POSITION_BENCH
#include "../../experiments/haven_position.c"
#endif
#include "../../experiments/haven_wall_bench.c"
#endif
#endif
