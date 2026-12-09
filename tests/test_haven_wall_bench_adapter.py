"""Compile the actual wall bench adapter with mocked GPIO, time and input probe.

This exercises output sequencing and ZCL callbacks, not electrical contacts.
"""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_wall_bench_adapter(tmp_path):
    harness = tmp_path / "adapter.c"
    harness.write_text(r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define HAVEN_B3Z_WALL_BENCH 1
#define HAVEN_B3Z_INPUT_PROBE 1
#include "telink/haven_diag.h"
#include "haven_wall_arbiter.c"
#include "haven_wall_bench.c"

static uint32_t now, last_off;
static uint8_t raw, outputs, configured, cleared;
static bool stable;
static unsigned writes, notifications;
uint32_t hal_millis(void) { return now; }
void haven_input_poll(void) {}
uint8_t haven_input_raw_levels(void) { return raw; }
bool haven_input_confirmed(uint8_t v) { return stable && raw == v && v <= 3; }
hal_gpio_pin_t hal_gpio_parse_pin(const char *s) {
    if (!strcmp(s, "D2")) return 1;
    if (!strcmp(s, "C3")) return 2;
    return HAL_INVALID_PIN;
}
void hal_gpio_clear(hal_gpio_pin_t pin) {
    assert(pin == 1 || pin == 2);
    ++writes;
    cleared |= pin;
    uint8_t before = outputs;
    outputs &= (uint8_t)~pin;
    if (before && !outputs) last_off = now;
}
void hal_gpio_init(hal_gpio_pin_t pin, uint8_t input, hal_gpio_pull_t pull) {
    assert(!input && pull == HAL_GPIO_PULL_NONE);
    assert(pin == 1 || pin == 2);
    assert(cleared == 3 && outputs == 0);
    configured |= pin;
}
void hal_gpio_set(hal_gpio_pin_t pin) {
    assert(pin == 1 || pin == 2);
    assert(configured == 3 && outputs == 0);
    assert((uint32_t)(now - last_off) >= 1000u);
    ++writes;
    outputs |= pin;
    assert(outputs != 3);
}
void hal_zigbee_notify_attribute_changed(uint8_t ep, uint16_t cluster, uint16_t attr) {
    assert(ep == 1 && cluster == 0x0102 && attr == 0xff00);
    ++notifications;
}
static hal_zigbee_cluster clusters[3];
static hal_zigbee_endpoint ep = {.endpoint=1, .clusters=clusters};
static void reset(uint8_t initial) {
    wall_ready = raw_conflict = stable_conflict = false;
    applied_mask = commanded_motion = 0;
    now = last_off = 0;
    writes = notifications = 0;
    outputs = configured = cleared = 0;
    raw = initial;
    stable = false;
    haven_wall_init();
}
static void check(uint32_t t, uint8_t r, bool confirmed, uint8_t expected) {
    now = t; raw = r; stable = confirmed;
    haven_wall_poll();
    assert(outputs == expected);
    assert(commanded_motion == expected);
}
static hal_zigbee_cmd_result_t command(uint8_t cmd) {
    return clusters[0].cmd_callback(1, 0x0102, cmd, NULL, 0);
}
int main(void) {
    haven_wall_add_to_endpoint(&ep);
    assert(ep.cluster_count == 1 && clusters[0].cluster_id == 0x0102);
    assert(clusters[0].attribute_count == 2);
    assert(clusters[0].attributes[1].attribute_id == 0xff00);
    assert(clusters[0].attributes[1].flag == ATTR_READONLY);

    reset(255); /* unavailable metadata/input gate */
    assert(!wall_ready && !writes && !configured);
    assert(command(0) == HAL_ZIGBEE_ACTION_DENIED);
    reset(1); /* held button at startup */
    assert(wall_ready && configured == 3 && !outputs);
    check(1000, 1, true, 0);
    assert(command(0) == HAL_ZIGBEE_ACTION_DENIED);
    check(1100, 3, true, 0);
    check(1200, 1, false, 0);
    assert(command(1) == HAL_ZIGBEE_ACTION_DENIED);
    check(1250, 1, true, 1);
    check(1300, 3, true, 1);
    check(1400, 0, false, 0); /* raw conflict: immediate off */
    check(1450, 0, true, 0);
    assert(command(0) == HAL_ZIGBEE_ACTION_DENIED);
    check(1500, 2, false, 0);
    check(1550, 2, true, 0);
    check(2399, 2, true, 0);
    check(2400, 2, true, 2);
    check(2450, 3, true, 2);
    check(2500, 2, true, 0); /* same-direction second press stops */
    check(2550, 3, true, 0);
    check(2600, 1, true, 0); /* queue UP */
    check(2700, 3, true, 0);
    check(3500, 3, false, 0); /* unstable at deadline */
    check(3550, 3, true, 1);
    check(5549, 3, true, 1);
    check(5550, 3, true, 0); /* actual bench pulse limit */
    assert(command(5) == HAL_ZIGBEE_ACTION_DENIED);
    now = 6550;
    assert(command(1) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 2);
    now = 6600;
    assert(command(0) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    now = 6650;
    assert(command(2) == HAL_ZIGBEE_CMD_PROCESSED && outputs == 0);
    check(8000, 3, true, 0);

    reset(3);
    check(0, 3, true, 0);
    check(1000, 1, true, 1);
    check(1100, 0, false, 0);
    check(1150, 1, true, 0); /* unconfirmed conflict: no release-to-run */
    check(3000, 1, true, 0);
    check(3100, 3, true, 0);
    check(3150, 3, true, 0);
    check(3200, 1, true, 1);
    check(3300, 0, true, 0);
    assert(command(2) == HAL_ZIGBEE_CMD_PROCESSED);
    check(3400, 2, true, 0); /* STOP during conflict blocks restart */
    check(5000, 2, true, 0);
    check(5100, 3, true, 0);
    check(5150, 3, true, 0);
    check(5200, 2, true, 2);
    check(5300, 255, false, 0); /* missing input data: fail closed */
    check(7000, 2, true, 0);
    return 0;
}
""")
    exe = tmp_path / "adapter"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "src"), "-I", str(ROOT / "experiments"),
         str(harness), "-o", str(exe)], check=True,
    )
    subprocess.run([str(exe)], check=True)
