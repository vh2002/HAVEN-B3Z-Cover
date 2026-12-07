"""Validate the strict C factory parser against real reference dumps."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FACTORY = ROOT / "bin/_factory/telink"

def test_haven_real_factory_records(tmp_path):
    source = tmp_path / "factory.c"
    source.write_text(r'''
#include <assert.h>
#include <stdio.h>
#include "tuya_gpio_probe.c"

int main(int argc, char **argv) {
    assert(argc == 3);
    uint8_t sector[TUYA_SECTOR_SIZE];
    struct tuya_gpio_result r;
    FILE *f = fopen(argv[1], "rb");
    assert(f && fseek(f, 0xf8000, SEEK_SET) == 0);
    assert(fread(sector, 1, sizeof(sector), f) == sizeof(sector));
    fclose(f);
    assert(tuya_parse_factory_record(sector, sizeof(sector), &r) == TUYA_OK);
    assert(r.offset == 10 && r.value[CH_NUM] == 2);
    assert(r.value[RL1_PIN] == 12 && r.value[RL2_PIN] == 11);
    assert(r.value[RL1_LV] == 1 && r.value[RL2_LV] == 1);
    assert(r.value[I_BT1] == 5 && r.value[I_BT2] == 4);
    sector[10] ^= 1;
    assert(tuya_parse_factory_record(sector, sizeof(sector), &r) == TUYA_BAD_INPUT);
    assert(r.value[RL1_PIN] == -1);
    f = fopen(argv[2], "rb");
    assert(f && fseek(f, 0xf8000, SEEK_SET) == 0);
    assert(fread(sector, 1, sizeof(sector), f) == sizeof(sector));
    fclose(f);
    assert(tuya_parse_factory_record(sector, sizeof(sector), &r) == TUYA_NOT_FOUND);
    assert(r.value[RL1_PIN] == -1);
    return 0;
}
''')
    exe = tmp_path / "factory"
    subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-I", str(ROOT / "experiments"), str(source), "-o", str(exe)], check=True)
    subprocess.run([str(exe), str(FACTORY / "MODULE_GIRIER_TS0002.bin"),
                    str(FACTORY / "MODULE_GIRIER_TS130F_1GANG.bin")], check=True)

def test_haven_offline_decoder(tmp_path):
    import importlib.util
    import pytest
    spec = importlib.util.spec_from_file_location("diag_decoder", ROOT / "helper_scripts/decode_haven_diag.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    fields = {"ch_num": 2, "rl1_pin": 12, "rl2_pin": 11, "rl1_lv": 1, "rl2_lv": 1,
              "i_bt1": 5, "i_bt2": 4}
    snapshot = "".join(f"{fields[k]:02X}" if k in fields else "--" for k in mod.FIELDS)
    result = mod.decode(1048576, 0, snapshot)
    assert result["factory_fields"]["rl1_pin"] == 12
    assert result["factory_fields"]["bt1_pin"] is None
    assert result["verified_b3z_pin_mapping"] is False
    assert all(v is None for v in mod.decode(524288, 1, "--"*19)["factory_fields"].values())
    with pytest.raises(ValueError):
        mod.decode(524288, 0, snapshot)
    with pytest.raises(ValueError):
        mod.decode(1048576, 4, snapshot)
    with pytest.raises(ValueError):
        mod.decode(1048576, 0, "GG" + snapshot[2:])
