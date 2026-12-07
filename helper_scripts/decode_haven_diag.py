#!/usr/bin/env python3
"""Decode a read-only HAVEN diagnostic snapshot. Never emits a flash config."""
import argparse
import json

FIELDS = (
    "ch_num", "rl1_pin", "rl2_pin", "rl1_lv", "rl2_lv",
    "bt1_pin", "bt2_pin", "i_bt1", "i_bt2", "bt1_lv", "bt2_lv",
    "total_bt_pin", "netled1_pin", "netled1_lv", "bt_type",
    "rl_on1_pin", "rl_off1_pin", "rl_on2_pin", "rl_off2_pin",
)
STATUS = {0: "CRC-valid candidate", 1: "unsupported flash", 2: "not found",
          3: "ambiguous", 4: "invalid record or CRC"}


def decode(flash_size: int, status: int, snapshot: str) -> dict:
    if status not in STATUS or len(snapshot) != 2 * len(FIELDS):
        raise ValueError("Invalid diagnostic response")
    if flash_size < 0:
        raise ValueError("Invalid flash size")
    values = {}
    for i, key in enumerate(FIELDS):
        pair = snapshot[2*i:2*i+2]
        if pair == "--":
            values[key] = None
        elif all(c in "0123456789abcdefABCDEF" for c in pair):
            values[key] = int(pair, 16)
        else:
            raise ValueError("Invalid hexadecimal field")
    if status == 0:
        if flash_size != 1048576 or values["ch_num"] != 2:
            raise ValueError("Inconsistent successful snapshot")
        r1, r2 = values["rl1_pin"], values["rl2_pin"]
        if r1 is None or r2 is None or r1 == r2 or max(r1, r2) > 16:
            raise ValueError("Inconsistent relay pin candidates")
    elif any(v is not None for v in values.values()):
        raise ValueError("Unexpected data on unsuccessful probe")
    return {"flash_size": flash_size, "status": STATUS[status],
            "factory_fields": values,
            "verified_b3z_pin_mapping": False}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("flash_size", type=int)
    parser.add_argument("status", type=int)
    parser.add_argument("snapshot")
    args = parser.parse_args()
    print(json.dumps(decode(args.flash_size, args.status, args.snapshot), indent=2))
