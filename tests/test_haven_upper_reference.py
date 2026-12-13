"""Host-only combined real-time controller. No hardware or firmware output."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_upper_reference(tmp_path):
    harness = tmp_path / "controller.c"
    harness.write_text(r"""
#include <assert.h>
#include "haven_real_controller.h"

static hr_controller r;
static hr_settings s = {.up_ms=24000,.down_ms=22000,.hard_limit_ms=30000};
static void step(uint32_t t, uint8_t raw, hw_cmd cmd, uint8_t out) {
    hrc_step(&r,t,raw,cmd,true);
    assert(hrc_output(&r)==out);
    assert(hrc_output(&r)!=3);
}
static void reset(uint32_t t) {
    hrc_init(&r,t);
    assert(hrc_commission(&r,&s,t,3));
    step(t+1,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
}
int main(void) {
    reset(0);
    step(1000,3,HW_IDLE,0);
    step(2000,3,HW_DOWN,1);
    step(25999,3,HW_IDLE,1);
    step(26000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100);
    step(26999,3,HW_IDLE,0);
    step(27000,3,HW_IDLE,2);
    step(38000,3,HW_IDLE,2);
    assert(hp_percent(&r.position)==50);
    step(49000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==0);
    reset(50000);
    assert(hrc_target(&r,51000,3,25));
    assert(hrc_output(&r)==1);
    step(75000,3,HW_STOP,0); /* STOP wins even at deadline */
    assert(hp_percent(&r.position)==255);
    step(76000,3,HW_UP,1);
    step(100000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100);
    reset(101000);
    step(102000,2,HW_IDLE,1); /* physical DOWN requests upper reference */
    step(102020,3,HW_IDLE,1);
    step(103000,2,HW_IDLE,0); /* second press stops */
    assert(hp_percent(&r.position)==255);
    step(103020,3,HW_IDLE,0);
    step(104000,2,HW_IDLE,1);
    step(128000,0,HW_IDLE,0); /* conflict on deadline */
    assert(hp_percent(&r.position)==255);
    step(128020,3,HW_IDLE,0);
    reset(130000);
    step(131000,3,HW_UP,1);
    step(132000,255,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
    reset(140000);
    step(141000,3,HW_UP,1);
    step(171000,3,HW_IDLE,0); /* hard timeout */
    assert(r.fault && hp_percent(&r.position)==255);
    reset(180000);
    step(181000,3,HW_UP,1);
    reset(182000); /* interrupted power / reboot */
    step(184000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==255);
    reset(200000);
    assert(hrc_target(&r,201000,3,50));
    step(225000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100 && r.target_active);
    step(225999,3,HW_IDLE,0);
    step(226000,3,HW_IDLE,2);
    step(237000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==50);
    reset(240000);
    assert(hrc_target(&r,241000,3,25));
    step(265000,3,HW_IDLE,0);
    step(265500,3,HW_STOP,0);
    step(267000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100 && !r.target_active);
    reset(270000);
    step(271000,2,HW_IDLE,1);
    step(295000,2,HW_IDLE,0);
    step(296000,2,HW_IDLE,0); /* no second leg while held */
    step(296020,3,HW_IDLE,2);
    step(318020,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==0);
    reset(320000);
    assert(hrc_target(&r,321000,3,50));
    step(345000,3,HW_IDLE,0);
    reset(345500);
    step(347000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==255 && !r.target_active);
    reset(350000);
    step(351000,1,HW_IDLE,1); /* normal local UP */
    step(351020,3,HW_IDLE,1);
    step(375000,3,HW_IDLE,0);
    step(376000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==100 && !r.target_active);
    s.switch_reverse=true;
    s.motor_reverse=true;
    reset(380000);
    step(381000,1,HW_IDLE,2); /* reversed local DOWN, reversed physical output */
    step(381020,3,HW_IDLE,2);
    step(405000,3,HW_IDLE,0);
    step(406000,3,HW_IDLE,1);
    step(428000,3,HW_IDLE,0);
    assert(hp_percent(&r.position)==0);
    return 0;
}
""")
    exe = tmp_path / "controller"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-DHAVEN_HOST_REAL_TRAVEL=1", "-DHAVEN_B3Z_TIMING_BENCH=1", "-DHAVEN_B3Z_FULL_TRAVEL_TEST=1", "-DHAVEN_B3Z_AUTO_REFERENCE=1",
         "-I", str(ROOT / "experiments"), str(harness),
         *[str(ROOT / "experiments" / name) for name in (
             "haven_real_controller.c", "haven_real_travel.c",
             "haven_wall_arbiter.c", "haven_position.c")],
         "-o", str(exe)], check=True,
    )
    subprocess.run([str(exe)], check=True)
