"""The fail-safe round a research job on Tachi (docs/research-station.md, "Protecting Tachi").

It only reads the machine: it changes no fan, turbo, firmware, firewall or Folding@home setting.
Whatever it cannot read counts as unsafe.
"""
import glob
import os
import subprocess

LIMIT_C = 80.0  # the Folding@home guard's limit
START_C = 70.0  # a job starts only well below it
# Tachi's processor sensors, by coretemp label, as commissioned: the package and four cores. One that
# vanished between jobs, label and all, leaves nothing else to show it was ever there.
INVENTORY = ("Package id 0", "Core 0", "Core 1", "Core 2", "Core 3")


class SensorError(Exception):
    pass


def _read(path):
    with open(path, encoding="ascii") as f:
        return f.read().strip()


def _fah_state():
    try:
        return subprocess.run(["systemctl", "is-active", "fah-client.service"], capture_output=True, text=True,
                              timeout=5).stdout.strip()
    except (OSError, subprocess.TimeoutExpired):
        return "unknown"


class Guard:
    def __init__(self, home, sys_root="/sys", proc_root="/proc", fah_state=_fah_state):
        self.sys_root, self.proc_root, self.fah_state = sys_root, proc_root, fah_state
        self.latch = os.path.join(home, "thermal-latch")
        self.hottest = None
        self.sensors = set()  # every sensor seen: one that goes missing fails the reading

    def temperature(self):
        """The hottest of the processor's sensors, in °C. All of them, or an error: a sensor that stops
        answering may be the hot one, so the others say nothing for it."""
        try:
            zones = [os.path.dirname(p) for p in glob.glob(os.path.join(self.sys_root, "class/hwmon/hwmon*/name"))
                     if _read(p) == "coretemp"]
            inputs = {p for z in zones for p in glob.glob(os.path.join(z, "temp*_input"))}
            # A label with no reading beside it is a sensor already gone at the first look.
            named = {p[:-len("label")] + "input" for z in zones for p in glob.glob(os.path.join(z, "temp*_label"))}
            missing = (self.sensors | named) - inputs
            if missing:
                raise SensorError(f"a CPU temperature sensor is missing: {os.path.basename(sorted(missing)[0])}")
            values = [int(_read(p)) / 1000 for p in sorted(inputs)]
        except (OSError, ValueError) as error:
            raise SensorError(f"cannot read the CPU temperature: {error}") from None
        if not values or not all(1 <= v <= 125 for v in values):
            raise SensorError("no believable CPU temperature sensor")
        self.sensors |= inputs
        self.hottest = max(max(values), self.hottest or 0)
        return max(values)

    def absent(self):
        """The commissioned sensors that no coretemp label names. temperature() holds each to a reading."""
        labels = {_read(p) for p in glob.glob(os.path.join(self.sys_root, "class/hwmon/hwmon*/temp*_label"))
                  if _read(os.path.join(os.path.dirname(p), "name")) == "coretemp"}
        return [name for name in INVENTORY if name not in labels]

    def folding(self):
        """Why folding rules out research, or None."""
        state = self.fah_state()
        if state not in ("inactive", "failed"):
            return f"Folding@home is not stopped (fah-client is {state})"
        for path in glob.glob(os.path.join(self.proc_root, "[0-9]*/comm")):
            try:
                if _read(path).startswith("FahCore"):
                    return "a Folding@home core is running"
            except OSError:
                pass  # the process ended
        return None

    def before(self):
        """Why no job may start, or None."""
        if os.path.exists(self.latch):
            return f"a thermal stop is latched; the owner removes {self.latch} after checking the machine"
        try:
            now = self.temperature()
            absent = self.absent()
            turbo_off = _read(os.path.join(self.sys_root, "devices/system/cpu/intel_pstate/no_turbo")) == "1"
        except (SensorError, OSError) as error:
            return str(error)
        if absent:
            return f"a commissioned CPU temperature sensor is absent: {', '.join(absent)}"
        if now >= START_C:
            return f"the CPU is at {now:.0f} °C; a job starts only below {START_C:.0f} °C"
        if not turbo_off:
            return "turbo is on; the agreed envelope has it off"
        return self.folding()

    def during(self):
        """Why the running job must be killed now, or None. A heat or sensor stop is latched."""
        try:
            now = self.temperature()
        except SensorError as error:
            return self._trip(str(error))
        if now >= LIMIT_C:
            return self._trip(f"the CPU reached {now:.0f} °C")
        return self.folding()

    def _trip(self, why):
        reason = f"thermal stop: {why}"
        with open(self.latch, "w", encoding="utf-8") as f:
            f.write(reason + "\n")
        return reason

    def wrap(self, command, limits):
        """The command inside a systemd scope with hard memory, CPU and time limits, at the lowest priority."""
        return ["systemd-run", "--user", "--scope", "--quiet", "--collect",
                "-p", f"MemoryMax={limits['max_memory_mb']}M", "-p", "MemorySwapMax=0",
                "-p", "CPUQuota=100%", "-p", "CPUWeight=1", "-p", f"RuntimeMaxSec={limits['max_runtime_s'] + 10}",
                "--", "nice", "-n", "19", *command]
