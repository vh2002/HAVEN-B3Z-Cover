"""Host checks for experimental B3Z code; no device access or firmware output."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]

def test_tuya_parser(tmp_path):
    exe = tmp_path / "parser"
    subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-DTUYA_GPIO_SELFTEST", str(ROOT / "experiments/tuya_gpio_probe.c"),
                    "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

def test_haven_guarded_probe(tmp_path):
    exe = tmp_path / "probe"
    subprocess.run(["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
                    "-DHAVEN_PROBE_SELFTEST", str(ROOT / "experiments/tuya_gpio_probe_telink.c"),
                    "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
