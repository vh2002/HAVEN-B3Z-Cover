/* Only included in the compile-only, two-second GPIO bench variant.
 * Use the same exact factory-map gate and HAL as the v139 wall adapter.
 * No relay-contact feedback. No claim of motor suitability. */
#include "hal/gpio.h"

static hal_gpio_pin_t real_pin_1, real_pin_2;
static bool real_gpio_ready;

static void real_gpio_clear(void) {
    if (!real_gpio_ready) return;
    hal_gpio_clear(real_pin_1);
    hal_gpio_clear(real_pin_2);
}
static bool real_gpio_init(void) {
    real_gpio_ready = false;
    if (haven_input_raw_levels() > 3) return false;
    real_pin_1 = hal_gpio_parse_pin("D2");
    real_pin_2 = hal_gpio_parse_pin("C3");
    if (real_pin_1 == HAL_INVALID_PIN || real_pin_2 == HAL_INVALID_PIN ||
        real_pin_1 == real_pin_2) return false;
    /* Preload low before enabling output, as in the v139 adapter. */
    hal_gpio_clear(real_pin_1);
    hal_gpio_clear(real_pin_2);
    hal_gpio_init(real_pin_1, 0, HAL_GPIO_PULL_NONE);
    hal_gpio_init(real_pin_2, 0, HAL_GPIO_PULL_NONE);
    real_gpio_ready = true;
    return true;
}
static void real_gpio_set(uint8_t next) {
    if (!real_gpio_ready) return;
    real_gpio_clear();
    if (next == 1) hal_gpio_set(real_pin_1);
    else if (next == 2) hal_gpio_set(real_pin_2);
}
