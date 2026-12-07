/* Compile-only diagnostic integration. No flash writes or GPIO actions here. */
#include "haven_diag.h"
#include "../../experiments/tuya_gpio_probe_telink.c"

uint32_t haven_diag_flash_size;
uint8_t  haven_diag_status = 0xff;
uint8_t  haven_diag_values[1 + 2 * HAVEN_DIAG_FIELD_COUNT];

void haven_diag_collect(void) {
    static const char         hex[] = "0123456789ABCDEF";
    struct haven_probe_report report;

    haven_diag_status     = (uint8_t)haven_telink_gpio_probe(&report);
    haven_diag_flash_size = report.flash_size;
    haven_diag_values[0]  = 2 * HAVEN_DIAG_FIELD_COUNT;
    for (unsigned i = 0; i < HAVEN_DIAG_FIELD_COUNT; i++) {
        int value = report.gpio.value[i];
        haven_diag_values[1 + 2 * i] = value < 0 ? '-' : hex[(unsigned)value >> 4];
        haven_diag_values[2 + 2 * i] = value < 0 ? '-' : hex[(unsigned)value & 15];
    }
}
