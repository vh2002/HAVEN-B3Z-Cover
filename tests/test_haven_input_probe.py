"""Exercise the actual input-probe C code with mocked factory and GPIO boundaries.

No device access, SDK hardware emulation, or physical interlock claim.
The separate factory-record tests exercise the real parser and CRC checks.
"""
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_input_probe_guard_and_debounce(tmp_path):
    source_dir = tmp_path / "src" / "telink"
    source_dir.mkdir(parents=True)
    for name in ("haven_diag.c", "haven_diag.h"):
        shutil.copyfile(ROOT / "src" / "telink" / name, source_dir / name)
    experiment = tmp_path / "experiments"
    experiment.mkdir()
    (experiment / "tuya_gpio_probe_telink.c").write_text(r"""
#include <stdint.h>
enum { RL1_PIN, RL2_PIN, RL1_LV, RL2_LV, I_BT1, I_BT2 };
struct haven_probe_report {
    uint32_t flash_size;
    struct { int value[19]; } gpio;
};
static struct haven_probe_report fixture;
static unsigned fixture_status;
static unsigned haven_telink_gpio_probe(struct haven_probe_report *report) {
    *report = fixture;
    return fixture_status;
}
""")
    harness = tmp_path / "harness.c"
    harness.write_text(r"""
#include <assert.h>
#include <stdint.h>
#include <string.h>
#define HAVEN_B3Z_INPUT_PROBE 1
#include "src/telink/haven_diag.c"

static uint32_t now;
static uint8_t raw;
static unsigned inits, reads;
uint32_t hal_millis(void) { return now; }
hal_gpio_pin_t hal_gpio_parse_pin(const char *s) {
    if (!strcmp(s, "C2")) return 0x204;
    if (!strcmp(s, "B5")) return 0x120;
    return HAL_INVALID_PIN;
}
void hal_gpio_init(hal_gpio_pin_t pin, uint8_t input, hal_gpio_pull_t pull) {
    assert(input == 1 && pull == HAL_GPIO_PULL_NONE);
    assert(inits < 2);
    assert(pin == (inits == 0 ? 0x204 : 0x120));
    ++inits;
}
uint8_t hal_gpio_read(hal_gpio_pin_t pin) {
    assert(inits == 2);
    ++reads;
    assert(pin == 0x204 || pin == 0x120);
    return pin == 0x204 ? raw & 1u : (raw >> 1) & 1u;
}
/* Intentionally no GPIO set/clear or cover-command implementation. */
static void tick(uint32_t ms) { now += ms; haven_input_poll(); }
static void expect(uint8_t level, uint32_t s1, uint32_t s2) {
    assert(haven_input_levels == level);
    assert(haven_input_s1_edges == s1 && haven_input_s2_edges == s2);
}
static void reject(void) {
    haven_diag_collect();
    haven_input_init();
    tick(100);
    assert(inits == 0 && reads == 0);
    expect(255, 0, 0);
}
int main(void) {
    fixture.flash_size = 1048576u;
    int valid[] = {13, 11, 1, 1, 10, 5};
    for (unsigned i = 0; i < 6; ++i) fixture.gpio.value[i] = valid[i];
    fixture_status = 1;
    reject();
    fixture_status = 0;
    fixture.flash_size = 524288u;
    reject();
    fixture.flash_size = 1048576u;
    for (unsigned i = 0; i < 6; ++i) {
        fixture.gpio.value[i] = -1;
        reject();
        fixture.gpio.value[i] = valid[i];
    }
    now = UINT32_MAX - 30u;
    haven_diag_collect();
    haven_input_init();
    assert(inits == 2 && reads == 2);
    tick(19); assert(reads == 2);
    tick(1); assert(reads == 4); expect(255, 0, 0);
    tick(20); expect(255, 0, 0);
    tick(20); expect(0, 0, 0); /* clock wrap; initial state is not an edge */

    raw = 1; tick(20); expect(0, 0, 0);
    raw = 0; tick(20); expect(0, 0, 0);
    raw = 1; tick(20); expect(0, 0, 0);
    tick(20); expect(0, 0, 0);
    tick(20); expect(1, 1, 0);
    tick(1000); expect(1, 1, 0);
    raw = 3; tick(20); tick(20); expect(1, 1, 0);
    tick(20); expect(3, 1, 1);
    raw = 0; tick(20); tick(20); tick(20); expect(0, 2, 2);
    assert(inits == 2);
    return 0;
}
""")
    exe = tmp_path / "input_probe"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "src"), str(harness), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe)], check=True)
