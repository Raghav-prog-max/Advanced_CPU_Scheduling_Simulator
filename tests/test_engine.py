import json
import os
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# Compilers on Windows add ".exe" to the output file name.
ENGINE = ROOT / ("scheduler_engine.exe" if os.name == "nt" else "scheduler_engine")

SAMPLE = (
    "P1 0 5 2\n"
    "P2 1 3 1\n"
    "P3 2 2 3\n"
)


class SchedulingEngineTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not ENGINE.exists():
            raise RuntimeError("Build the C engine with make before testing.")

    def run_algorithm(self, algorithm, quantum=2, data=SAMPLE):
        result = subprocess.run(
            [str(ENGINE), algorithm, str(quantum)],
            input=data,
            capture_output=True,
            text=True,
            check=True,
            timeout=5,
        )
        return json.loads(result.stdout)

    def test_fcfs_hand_calculated(self):
        result = self.run_algorithm("fcfs")
        processes = {p["id"]: p for p in result["processes"]}

        self.assertEqual(processes["P1"]["completion"], 5)
        self.assertEqual(processes["P2"]["completion"], 8)
        self.assertEqual(processes["P3"]["completion"], 10)

        self.assertEqual(processes["P1"]["waiting"], 0)
        self.assertEqual(processes["P2"]["waiting"], 4)
        self.assertEqual(processes["P3"]["waiting"], 6)

    def test_sjf_completes_every_process(self):
        result = self.run_algorithm("sjf")
        self.assertEqual(len(result["processes"]), 3)
        self.assertTrue(
            all(p["completion"] > 0 for p in result["processes"])
        )

    def test_srtf_completes_every_process(self):
        result = self.run_algorithm("srtf")
        self.assertEqual(len(result["processes"]), 3)
        self.assertTrue(
            all(p["turnaround"] >= p["burst"] for p in result["processes"])
        )

    def test_round_robin_completes_every_process(self):
        result = self.run_algorithm("rr", quantum=2)
        self.assertEqual(len(result["processes"]), 3)
        self.assertTrue(
            all(p["completion"] > 0 for p in result["processes"])
        )

    def test_idle_time_is_shown(self):
        data = "P1 3 2 1\n"
        result = self.run_algorithm("fcfs", data=data)
        self.assertEqual(result["segments"][0]["id"], "IDLE")
        self.assertEqual(result["segments"][0]["start"], 0)
        self.assertEqual(result["segments"][0]["end"], 3)

    def test_invalid_burst_is_rejected(self):
        result = subprocess.run(
            [str(ENGINE), "fcfs", "2"],
            input="P1 0 0 1\n",
            capture_output=True,
            text=True,
        )
        self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()