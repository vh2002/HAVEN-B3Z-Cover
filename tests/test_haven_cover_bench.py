"""Run only with the separately compiled motor-disconnected B3Z bench stub."""
import os

import pytest
from client import StubProc
from conftest import Device
from zcl_consts import (
    ZCL_WINDOW_COVERING_MOVING_STOPPED,
    ZCL_WINDOW_COVERING_MOVING_OPENING,
    ZCL_WINDOW_COVERING_MOVING_CLOSING,
)

pytestmark = pytest.mark.skipif(
    os.environ.get("HAVEN_B3Z_BENCH_TEST") != "1",
    reason="requires the fixed B3Z bench stub, not normal firmware",
)

@pytest.fixture
def bench():
    # Deliberately pass a different stored pin configuration; the bench must ignore it.
    with StubProc(device_config="Wrong;Wrong;RA0;RA1;") as proc:
        d = Device(proc)
        d.step_time(1000)
        yield d

def assert_outputs(d, opened=False, closed=False):
    assert d.get_gpio("D2", refresh=True) == opened
    assert d.get_gpio("C3", refresh=True) == closed

def test_bench_start_stop_and_timeout(bench):
    d = bench
    assert_outputs(d)
    d.zcl_cover_open(1)
    assert_outputs(d, opened=True)
    d.step_time(1999)
    assert_outputs(d, opened=True)
    d.step_time(1)
    assert_outputs(d)
    assert d.zcl_cover_get_moving(1) == ZCL_WINDOW_COVERING_MOVING_STOPPED
    d.step_time(1000)
    d.zcl_cover_open(1)
    assert_outputs(d, opened=True)
    d.zcl_cover_stop(1)
    assert_outputs(d)
    d.step_time(4000)
    assert_outputs(d)

def test_bench_reversal_and_cancel(bench):
    d = bench
    d.clear_events()
    d.zcl_cover_open(1)
    assert_outputs(d, opened=True)
    d.step_time(1000)
    d.zcl_cover_close(1)
    assert_outputs(d)
    d.step_time(999)
    assert_outputs(d)
    d.step_time(1)
    assert_outputs(d, closed=True)
    d.step_time(1000)
    d.zcl_cover_open(1)
    assert_outputs(d)
    d.zcl_cover_stop(1)
    d.step_time(4000)
    assert_outputs(d)
    states = {0x32: False, 0x23: False}
    for evt in d._events:
        if evt.kind == "gpio":
            pin = int(evt.payload["pin"])
            if pin in states:
                states[pin] = bool(int(evt.payload["value"]))
                assert not all(states.values())

def test_bench_no_percentage_motion_and_stop_priority(bench):
    d = bench
    d.zcl_cover_goto_position(1, 25)
    assert_outputs(d)
    d.zcl_cover_close(1)
    assert_outputs(d, closed=True)
    d.zcl_cover_open(1)
    d.zcl_cover_stop(1)
    assert_outputs(d)
    d.step_time(5000)
    assert_outputs(d)

def test_bench_repeated_commands_do_not_extend_pulse(bench):
    d = bench
    d.zcl_cover_open(1)
    d.step_time(1500)
    d.zcl_cover_open(1)
    d.step_time(500)
    assert_outputs(d)


@pytest.mark.parametrize("first,second,opened,closed", [
    ("zcl_cover_open", "zcl_cover_close", True, False),
    ("zcl_cover_close", "zcl_cover_open", False, True),
])
def test_bench_early_reversal_and_stop_cancels(bench, first, second, opened, closed):
    """Fast opposite commands must never overlap, and STOP cancels pending motion."""
    d = bench
    getattr(d, first)(1)
    assert_outputs(d, opened=opened, closed=closed)
    d.clear_events()
    d.step_time(100)
    getattr(d, second)(1)
    # v132 defers an early opposite request until minimum switch time.
    assert_outputs(d, opened=opened, closed=closed)
    d.step_time(899)
    assert_outputs(d, opened=opened, closed=closed)
    d.step_time(1)
    assert_outputs(d)
    d.step_time(999)
    assert_outputs(d)
    d.zcl_cover_stop(1)
    d.step_time(3000)
    assert_outputs(d)
    states = {0x32: opened, 0x23: closed}
    for evt in d._events:
        if evt.kind == "gpio":
            pin = int(evt.payload["pin"])
            if pin in states:
                states[pin] = bool(int(evt.payload["value"]))
                assert not all(states.values())
