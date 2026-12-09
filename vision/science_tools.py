"""Science tools for the ROSA Mars rover mission."""

import csv
import json
import math
import threading
import time
from datetime import datetime, timezone
from pathlib import Path

from langchain_core.tools import tool
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Temperature

from odom_tools import get_robot


TEMPERATURE_TOPIC = "/pico/temperature/object"
TEMPERATURE_TIMEOUT = 10.0
TEMPERATURE_SAMPLES = 3

RESULTS = Path(__file__).resolve().parent / "results"
MISSION_LOG = RESULTS / "mission_log.csv"

mission = {}


def begin_mission(request):
    """Initialize a new mission record."""
    mission.clear()
    mission.update({
        "mission_id": datetime.now(timezone.utc).strftime(
            "%Y%m%d_%H%M%S_%f"
        ),
        "started": time.monotonic(),
        "request": request,
        "temperature_c": None,
        "temperature_samples": [],
        "temperature_timestamp": "",
        "reported": False,
    })


def stationary(robot):
    """Check fused motion and raw encoder feedback freshness."""
    if not robot.feedback_fresh():
        return False

    if not robot.encoder_feedback_fresh():
        return False

    with robot.lock:
        v, w = robot.rates

    return abs(v) < 0.01 and abs(w) < 0.05


@tool
def measure_temperature() -> str:
    """Measure DS18B20 probe temperature near or in contact with the target.
    The rover must be stationary. Returns degrees Celsius
    using three fresh DS18B20 samples.
    """
    robot = get_robot()
    robot.stop()
    time.sleep(0.5)

    mission["temperature_c"] = None
    mission["temperature_samples"] = []
    mission["temperature_timestamp"] = ""

    if not stationary(robot):
        return (
            "Temperature measurement failed: "
            "stationary state not confirmed."
        )

    samples = []
    stamps = set()
    finished = threading.Event()

    start_ns = robot.get_clock().now().nanoseconds

    def callback(msg):
        stamp = (
            msg.header.stamp.sec * 1000000000
            + msg.header.stamp.nanosec
        )

        value = float(msg.temperature)

        if stamp < start_ns or stamp in stamps:
            return

        if not math.isfinite(value):
            return

        if not -55.0 <= value <= 125.0:
            return

        if not stationary(robot):
            return

        if len(samples) < TEMPERATURE_SAMPLES:
            stamps.add(stamp)
            samples.append(value)

        if len(samples) >= TEMPERATURE_SAMPLES:
            finished.set()

    subscription = robot.create_subscription(
        Temperature,
        TEMPERATURE_TOPIC,
        callback,
        qos_profile_sensor_data,
    )

    try:
        finished.wait(TEMPERATURE_TIMEOUT)
    finally:
        robot.destroy_subscription(subscription)

    if len(samples) < TEMPERATURE_SAMPLES:
        return (
            "Temperature measurement failed: "
            f"received {len(samples)} of "
            f"{TEMPERATURE_SAMPLES} required samples."
        )

    if not stationary(robot):
        return (
            "Temperature measurement failed: "
            "stationary state not confirmed."
        )

    average = sum(samples) / len(samples)

    mission["temperature_c"] = average
    mission["temperature_samples"] = samples[:]
    mission["temperature_timestamp"] = (
        datetime.now(timezone.utc).isoformat()
    )

    return (
        f"DS18B20 probe temperature: {average:.2f} C. "
        f"Sensor: DS18B20. "
        f"Samples: {samples}. "
        "Measurement taken while fused odometry "
        "indicated stationary. "
        "This estimates object surface temperature only when "
        "the human confirms probe contact and thermal stabilization. "
        "Physical contact is not independently verified."
    )


@tool
def report_findings(
    target: str,
    detection: str,
    approach_result: str,
    outcome: str,
    notes: str
) -> str:
    """Display and save mission findings.
    Provide the target, detection result, approach result,
    outcome (completed or failed), and relevant notes.
    Never invent measurements or claim verified distance.
    """
    if "mission_id" not in mission:
        return "Reporting failed: no active mission record."

    if mission.get("reported"):
        return "Mission findings already saved."

    robot = get_robot()
    robot.stop()
    time.sleep(0.5)

    stopped = stationary(robot)
    temperature = mission.get("temperature_c")

    elapsed = round(
        time.monotonic() - mission["started"], 2
    )

    outcome = outcome.strip().lower()

    if outcome not in ("completed", "failed"):
        outcome = "failed"

    if (
        temperature is None
        or not stopped
        or robot.estop_latched
        or elapsed > 300.0
    ):
        outcome = "failed"

    pose = robot.pose()

    row = {
        "mission_id": mission["mission_id"],
        "timestamp_utc": datetime.now(
            timezone.utc
        ).isoformat(),
        "request": mission["request"],
        "target": target,
        "detection": detection,
        "approach_result": approach_result,
        "temperature_c": (
            round(temperature, 4)
            if temperature is not None else ""
        ),
        "temperature_samples": json.dumps(
            mission.get("temperature_samples", [])
        ),
        "temperature_timestamp": mission.get(
            "temperature_timestamp", ""
        ),
        "sensor": "DS18B20",
        "stationary_confirmed": stopped,
        "emergency_stop": robot.estop_latched,
        "elapsed_seconds": elapsed,
        "fused_x_m": pose[0] if pose else "",
        "fused_y_m": pose[1] if pose else "",
        "fused_heading_deg": (
            math.degrees(pose[2]) if pose else ""
        ),
        "outcome": outcome,
        "notes": notes,
    }

    RESULTS.mkdir(parents=True, exist_ok=True)

    new_file = (
        not MISSION_LOG.exists()
        or MISSION_LOG.stat().st_size == 0
    )

    with MISSION_LOG.open("a", newline="") as f:
        writer = csv.DictWriter(
            f, fieldnames=list(row.keys())
        )
        if new_file:
            writer.writeheader()
        writer.writerow(row)

    mission["reported"] = True

    report = (
        "\n===== MARS ROVER SCIENCE REPORT =====\n"
        + json.dumps(row, indent=2)
        + f"\nSaved to: {MISSION_LOG}\n"
        + "Final target distance requires manual "
          "experimental measurement.\n"
        + "===================================="
    )

    print(report, flush=True)
    return report
