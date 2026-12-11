"""Long-duration checks of the pure estimator, without GPIO or target firmware."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_real_travel_position_math(tmp_path):
    harness = tmp_path / "long_travel.c"
    harness.write_text(r"""
#include <assert.h>
#include <stdint.h>
#include "haven_position.h"

int main(void) {
    hp_position p;
    hw_cmd direction;
    uint32_t duration;
    assert(hp_init(&p, 72000, 84000));
    assert(p.up_ms == 72000 && p.down_ms == 84000);
    assert(hp_percent(&p) == HP_UNKNOWN);
    assert(!hp_plan(&p, 50, &direction, &duration));

    /* Full timed motion without reference must not establish known position. */
    hp_begin(&p, HW_UP, 1000);
    hp_end(&p, 73000);
    assert(hp_percent(&p) == HP_UNKNOWN);

    assert(hp_reference(&p, 0));
    assert(hp_plan(&p, 75, &direction, &duration));
    assert(direction == HW_UP && duration == 54000);
    /* 32-bit wrapping clock and an interrupted movement. */
    uint32_t start = UINT32_MAX - 10000u;
    hp_begin(&p, direction, start);
    hp_update(&p, start + 36000u);
    assert(hp_percent(&p) == 50);
    hp_end(&p, start + 36000u);
    assert(hp_plan(&p, 25, &direction, &duration));
    assert(direction == HW_DOWN && duration == 21000);
    hp_begin(&p, direction, 30000);
    hp_end(&p, 51000);
    assert(hp_percent(&p) == 25);
    assert(hp_plan(&p, 25, &direction, &duration));
    assert(direction == HW_IDLE && duration == 0);

    /* Estimator's existing numeric limit, not a permitted motor runtime. */
    assert(hp_init(&p, 180000, 180000));
    assert(hp_reference(&p, 0));
    assert(hp_plan(&p, 100, &direction, &duration));
    assert(duration == 180000);
    hp_begin(&p, direction, 0);
    hp_update(&p, 179999);
    assert(!hp_reached(&p, 100));
    hp_end(&p, 180001);
    assert(p.bp == 10000 && hp_percent(&p) == 100);
    assert(hp_plan(&p, 0, &direction, &duration));
    assert(direction == HW_DOWN && duration == 180000);
    hp_begin(&p, direction, 200000);
    hp_end(&p, 400000);
    assert(p.bp == 0);
    assert(!hp_init(&p, 180001, 180000));
    assert(!p.configured && hp_percent(&p) == HP_UNKNOWN);
    return 0;
}
""")
    exe = tmp_path / "long_travel"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "experiments"), str(harness),
         str(ROOT / "experiments" / "haven_position.c"), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe)], check=True)
