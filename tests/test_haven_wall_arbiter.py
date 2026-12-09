"""Host-only HAVEN wall/remote arbiter; no hardware or OTA output."""
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def test_wall_arbiter(tmp_path):
    exe = tmp_path / "wall_arbiter"
    subprocess.run(
        ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "experiments"),
         str(ROOT / "experiments" / "haven_wall_arbiter.c"),
         str(ROOT / "experiments" / "haven_wall_arbiter_test.c"),
         "-o", str(exe)], check=True,
    )
    subprocess.run([str(exe)], check=True)
