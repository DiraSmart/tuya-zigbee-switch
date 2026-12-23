import pytest

from tests.client import StubProc
from tests.conftest import Device
from tests.zcl_consts import (
    ZCL_ATTR_BASIC_MULTI_PRESS_RESET_COUNT,
    ZCL_CLUSTER_BASIC,
)

HAL_ZIGBEE_NETWORK_NOT_JOINED = 0
HAL_ZIGBEE_NETWORK_JOINED = 1
HAL_ZIGBEE_NETWORK_JOINING = 2


def test_tries_to_join_on_startup_not_joined() -> None:
    with StubProc(device_config="A;B;LB0;", joined=False) as proc:
        device = Device(proc)

        data = device.status()
        assert data["joined"] == str(HAL_ZIGBEE_NETWORK_JOINING)


def test_led_is_blinking() -> None:
    with StubProc(device_config="A;B;LB0;", joined=False) as proc:
        device = Device(proc)

        state = device.get_gpio("B0", refresh=True)
        for _ in range(4):
            device.step_time(500)
            assert device.get_gpio("B0", refresh=True) != state
            state = not state


def test_led_stops_blinking_after_join() -> None:
    with StubProc(device_config="A;B;LB0;", joined=False) as proc:
        device = Device(proc)

        device.set_network(HAL_ZIGBEE_NETWORK_JOINED)

        state = device.get_gpio("B0", refresh=True)
        for _ in range(4):
            device.step_time(500)
            assert device.get_gpio("B0", refresh=True) == state


def test_shared_switch_indicator_turns_off_after_join() -> None:
    with StubProc(device_config="A;B;SA0u;IA1;", joined=False) as proc:
        device = Device(proc)

        assert device.get_gpio("A1", refresh=True)

        device.set_network(HAL_ZIGBEE_NETWORK_JOINED)

        assert not device.get_gpio("A1", refresh=True)


def test_auto_joining_after_kicked() -> None:
    with StubProc(device_config="A;B;LB0;") as proc:
        device = Device(proc)

        device.set_network(HAL_ZIGBEE_NETWORK_NOT_JOINED)

        data = device.status()
        assert data["joined"] == str(HAL_ZIGBEE_NETWORK_JOINING)


def test_no_steering_after_losing_network_it_belongs_to() -> None:
    with StubProc(device_config="A;B;LB0;") as proc:
        device = Device(proc)

        device.lose_network()
        device.step_time(1000)

        # The stack rejoins by itself; steering would only open the network.
        data = device.status()
        assert data["joined"] == str(HAL_ZIGBEE_NETWORK_NOT_JOINED)


def test_led_blinks_after_kicked() -> None:
    with StubProc(device_config="A;B;LB0;") as proc:
        device = Device(proc)

        device.set_network(HAL_ZIGBEE_NETWORK_NOT_JOINED)

        state = device.get_gpio("B0", refresh=True)
        for _ in range(4):
            device.step_time(500)
            assert device.get_gpio("B0", refresh=True) != state
            state = not state


@pytest.mark.parametrize(
    "device_config,button",
    [
        ("A;B;SA0u;RB1;", "A0"),
        ("A;B;XA0A1u;CB0B1;", "A0"),
        ("A;B;XA0A1u;CB0B1;", "A1"),
    ],
    ids=["switch", "cover_switch_open", "cover_switch_close"],
)
def test_leaves_on_multipress(device_config: str, button: str) -> None:
    with StubProc(device_config=device_config) as proc:
        device = Device(proc)
        assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)

        # 9 presses should not cause the device to leave the network
        for _ in range(9):
            device.click_button(button)

        assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)

        # 10th press should cause the device to leave the network
        device.click_button(button)
        assert device.status()["joined"] != str(HAL_ZIGBEE_NETWORK_JOINED)


def test_leaves_on_multipress_configurable() -> None:
    with StubProc(device_config="A;B;SA0u;RB1;") as proc:
        device = Device(proc)
        assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)

        # Set multi-press count to reset to 5 via Basic cluster
        device.write_zigbee_attr(
            1,
            ZCL_CLUSTER_BASIC,
            ZCL_ATTR_BASIC_MULTI_PRESS_RESET_COUNT,
            5,
        )

        # 4 presses should not cause the device to leave the network
        for _ in range(4):
            device.click_button("A0")

        assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)

        # 5th press should cause the device to leave the network
        device.click_button("A0")
        assert device.status()["joined"] != str(HAL_ZIGBEE_NETWORK_JOINED)


def test_multipress_reset_disabled_when_zero() -> None:
    with StubProc(device_config="A;B;SA0u;RB1;") as proc:
        device = Device(proc)
        assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)

        # Disable multi-press reset by setting to 0 via Basic cluster
        device.write_zigbee_attr(
            1,
            ZCL_CLUSTER_BASIC,
            ZCL_ATTR_BASIC_MULTI_PRESS_RESET_COUNT,
            0,
        )

        # Pressing up to 15 times should never cause the device to leave
        for i in range(1, 16):
            device.click_button("A0")
            assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED), (
                f"Device unexpectedly reset after {i} presses"
            )


def test_leaves_on_onboard_button_long_press() -> None:
    with StubProc(device_config="A;B;BA0u;") as proc:
        device = Device(proc)
        assert device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)

        device.press_button("A0")
        device.step_time(3000)

        assert device.status()["joined"] != str(HAL_ZIGBEE_NETWORK_JOINING)


def test_announces_after_join() -> None:
    with StubProc(device_config="A;B;LB0;", joined=False) as proc:
        device = Device(proc)

        device.set_network(HAL_ZIGBEE_NETWORK_JOINED)

        device.wait_for_announce()


@pytest.mark.parametrize(
    "uptime_ms,resets", [(0, True), (100_000, True), (130_000, False)]
)
def test_touch_hold_resets_only_after_power_up(uptime_ms: int, resets: bool) -> None:
    with StubProc(device_config="A;B;SA0u;RB1;") as proc:
        device = Device(proc)
        device.step_time(uptime_ms)

        device.press_button("A0")
        for _ in range(7):
            device.step_time(1000)

        joined = device.status()["joined"] == str(HAL_ZIGBEE_NETWORK_JOINED)
        assert joined != resets


def test_onboard_button_resets_at_any_time() -> None:
    with StubProc(device_config="A;B;BA0u;") as proc:
        device = Device(proc)
        device.step_time(130_000)

        device.press_button("A0")
        device.step_time(3000)

        assert device.status()["joined"] != str(HAL_ZIGBEE_NETWORK_JOINED)


def _count(device: Device, kind: str) -> int:
    device.status()
    return sum(e.kind == kind for e in device._events)


def test_boot_announce_waits_random_delay(monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setenv("STUB_RANDOM", "20000")
    with StubProc(device_config="A;B;SA0u;RB1;") as proc:
        device = Device(proc)

        device.step_time(19_000)
        assert _count(device, "zdo_announce") == 0
        assert _count(device, "zcl_report_confirmed") == 0

        device.step_time(2_000)
        device.wait_for_announce()
        assert _count(device, "zcl_report_confirmed") == 1


def test_relay_change_during_boot_delay_is_reported_right_away(
    monkeypatch: pytest.MonkeyPatch,
) -> None:
    monkeypatch.setenv("STUB_RANDOM", "20000")
    with StubProc(device_config="A;B;SA0u;RB1;") as proc:
        device = Device(proc)
        device.step_time(1_000)
        assert _count(device, "zcl_report_confirmed") == 0

        device.zcl_relay_on(2)
        device.step_time(100)
        assert _count(device, "zcl_report_confirmed") == 1
