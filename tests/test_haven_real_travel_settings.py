"""Host-only real travel record and deadline model; no GPIO or NVM access."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_real_travel_settings_and_deadline(tmp_path):
    harness = tmp_path / "real_settings.c"
    harness.write_text(r"""
#include <assert.h>
#include <string.h>
#include "haven_real_travel.h"

int main(void) {
    hr_settings s = {.up_ms=72000,.down_ms=84000,.hard_limit_ms=100000};
    hr_settings out = {0};
    uint8_t b[HR_RECORD_SIZE], bad[HR_RECORD_SIZE];
    for (unsigned i=0;i<4;i++) {
        s.switch_reverse = (i&1)!=0;
        s.motor_reverse = (i&2)!=0;
        assert(hr_encode(&s,b));
        assert(hr_decode(b,&out));
        assert(out.up_ms==72000 && out.down_ms==84000 && out.hard_limit_ms==100000);
        assert(out.switch_reverse==s.switch_reverse && out.motor_reverse==s.motor_reverse);
        for (unsigned j=0;j<HR_RECORD_SIZE;j++) {
            memcpy(bad,b,sizeof b);
            bad[j]^=1;
            assert(!hr_decode(bad,&out));
        }
    }
    memset(bad,0,sizeof bad);
    bad[0]=0x48; bad[1]=0x42; bad[2]=1;
    assert(!hr_decode(bad,&out)); /* old virtual record is not a real calibration */
    s.hard_limit_ms=80000;
    assert(!hr_encode(&s,b));
    s.hard_limit_ms=100000;
    s.up_ms=0;
    assert(!hr_valid(&s));
    s.up_ms=72000;
    hr_deadline d={0};
    assert(hr_check(&d,0)==HR_IDLE);
    uint32_t start=UINT32_MAX-20000u;
    assert(hr_begin(&d,&s,start,72000));
    assert(!hr_begin(&d,&s,start+40000u,72000));
    assert(hr_check(&d,start+71999u)==HR_RUNNING);
    assert(hr_check(&d,start+72000u)==HR_TARGET_DUE);
    assert(hr_check(&d,start+100000u)==HR_LIMIT_DUE);
    hr_cancel(&d);
    assert(hr_check(&d,start+100001u)==HR_IDLE);
    assert(!hr_begin(&d,&s,0,100001));
    assert(!hr_begin(&d,&s,0,0));
    assert(hr_begin(&d,&s,0,100000));
    assert(hr_check(&d,99999)==HR_RUNNING);
    assert(hr_check(&d,100000)==HR_LIMIT_DUE);
    hr_cancel(&d);
    return 0;
}
""")
    exe = tmp_path / "real_settings"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "experiments"), str(harness),
         str(ROOT / "experiments" / "haven_real_travel.c"), "-o", str(exe)],
        check=True,
    )
    subprocess.run([str(exe)], check=True)
