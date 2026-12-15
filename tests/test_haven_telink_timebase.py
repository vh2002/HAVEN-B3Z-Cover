"""Compile the actual Telink HAL against fake ticks and exercise cover outputs."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_telink_timebase_and_cover_wrap(tmp_path):
    (tmp_path / "tl_common.h").write_text(r"""
#include <stdint.h>
#define CLOCK_16M_SYS_TIMER_CLK_1MS 16000u
uint32_t clock_time(void);
unsigned char irq_disable(void);
void irq_restore(unsigned char previous);
""")
    harness = tmp_path / "wrap.c"
    harness.write_text(r"""
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include "hal/timer.h"
#include "haven_real_output.h"

static uint32_t ticks;
static unsigned char irq_enabled=1;
uint32_t clock_time(void) { return ticks; }
unsigned char irq_disable(void) {
    unsigned char previous=irq_enabled;
    irq_enabled=0;
    return previous;
}
void irq_restore(unsigned char previous) { irq_enabled=previous; }

static uint8_t pins[3];
static void clear(void *ctx) { *(uint8_t*)ctx=0; }
static void set(void *ctx, uint8_t mask) {
    assert(!*(uint8_t*)ctx && (mask==1 || mask==2));
    *(uint8_t*)ctx=mask;
}
static uint32_t ms(void *ctx) { (void)ctx; return hal_millis(); }

int main(void) {
    uint64_t absolute_ticks=0;
    assert(hal_millis()==0);
    /* Repeated sub-ms polls: retain remainder and preserve IRQ state. */
    for (unsigned i=0;i<32000;i++) {
        absolute_ticks++;
        ticks=(uint32_t)absolute_ticks;
        assert(hal_millis()==absolute_ticks/16000u);
    }
    assert(irq_enabled==1);
    irq_enabled=0;
    assert(hal_millis()==2 && irq_enabled==0);
    irq_enabled=1;
    /* Multiple raw wraps with irregular sampling, including near-max delta. */
    for (unsigned i=0;i<1000;i++) {
        absolute_ticks+=UINT32_C(4000000001);
        ticks=(uint32_t)absolute_ticks;
        assert(hal_millis()==(uint32_t)(absolute_ticks/16000u));
    }
    /* Exercise 32-bit millisecond rollover as well (49.7 days). */
    while (absolute_ticks/16000u < UINT32_MAX-1000u) {
        absolute_ticks+=UINT32_C(4000000000);
        ticks=(uint32_t)absolute_ticks;
        assert(hal_millis()==(uint32_t)(absolute_ticks/16000u));
    }
    absolute_ticks+=32000000u;
    ticks=(uint32_t)absolute_ticks;
    assert(hal_millis()==(uint32_t)(absolute_ticks/16000u));
    /* Start three equal 19s drives 10s before a raw wrap. */
    uint32_t to_wrap=0u-ticks;
    if(to_wrap<160000000u) {
        absolute_ticks+=to_wrap;
        ticks=(uint32_t)absolute_ticks;
        assert(hal_millis()==(uint32_t)(absolute_ticks/16000u));
    }
    to_wrap=0u-ticks;
    absolute_ticks+=to_wrap ? to_wrap-160000000u : UINT32_MAX-159999999u;
    ticks=(uint32_t)absolute_ticks;
    uint32_t now=hal_millis();
    assert(now==(uint32_t)(absolute_ticks/16000u));
    hr_controller r[3];
    hr_output o[3];
    hr_settings settings={.up_ms=19000,.down_ms=18500,.hard_limit_ms=20000};
    for(unsigned i=0;i<3;i++) {
        hrc_init(&r[i],now);
        hro_init(&o[i],(hr_output_io){.context=&pins[i],.clear_both=clear,.set_one=set,.millis=ms});
        assert(hrc_commission(&r[i],&settings,now,3));
        hrc_step(&r[i],now,3,HW_IDLE,true);
        assert(hrc_reference(&r[i],0,3));
    }
    /* One second after commissioning, begin simultaneous opening. */
    for(unsigned elapsed=0;elapsed<=20000;elapsed+=10) {
        if(elapsed) absolute_ticks+=160000u;
        ticks=(uint32_t)absolute_ticks;
        now=hal_millis();
        assert(now==(uint32_t)(absolute_ticks/16000u));
        for(unsigned i=0;i<3;i++) {
            hrc_step(&r[i],now,3,elapsed==1000?HW_UP:HW_IDLE,true);
            assert(hro_apply(&o[i],&r[i]));
            assert(!r[i].fault && !o[i].fault);
            assert(pins[i]==(elapsed>=1000 && elapsed<20000?1:0));
        }
    }
    for(unsigned i=0;i<3;i++) {
        assert(hp_percent(&r[i].position)==100);
        assert(o[i].last_run_ms==19000);
    }
    /* Actual hard-limit overrun still trips, without weakening protection. */
    absolute_ticks+=16000000u;
    ticks=(uint32_t)absolute_ticks;
    now=hal_millis();
    hrc_step(&r[0],now,3,HW_DOWN,true);
    assert(hro_apply(&o[0],&r[0]) && pins[0]==2);
    absolute_ticks+=320000000u;
    ticks=(uint32_t)absolute_ticks;
    now=hal_millis();
    hrc_step(&r[0],now,3,HW_IDLE,true);
    assert(!hro_apply(&o[0],&r[0]) && !pins[0] && r[0].fault && o[0].fault);
    return 0;
}
""")
    exe = tmp_path / "wrap"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-DHAVEN_HOST_REAL_TRAVEL=1", "-DHAVEN_B3Z_FULL_TRAVEL_TEST=1",
         "-DHAVEN_B3Z_FULL_GPIO_CANDIDATE=1", "-DHAVEN_B3Z_AUTO_REFERENCE=1",
         "-I", str(tmp_path), "-I", str(ROOT / "src"), "-I", str(ROOT / "experiments"),
         str(harness), str(ROOT / "src/telink/hal/timer.c"),
         *[str(ROOT / "experiments" / name) for name in (
             "haven_real_output.c", "haven_real_controller.c", "haven_real_travel.c",
             "haven_wall_arbiter.c", "haven_position.c")], "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
