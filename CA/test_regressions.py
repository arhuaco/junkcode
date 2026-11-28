"""Small CA regressions that build only the project's own C tools."""

import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import tempfile
import unittest


CA = Path(__file__).resolve().parent


class Regressions(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.build = Path(scratch.name)

    def command(self, *argv):
        return subprocess.run(
            argv, cwd=self.build, capture_output=True, text=True, timeout=30
        )

    def success(self, *argv):
        result = self.command(*argv)
        self.assertEqual(result.returncode, 0, f"{argv}:\n{result.stdout}\n{result.stderr}")
        return result.stdout

    def compile(self, name, directory, *sources, flags=()):
        src = CA / directory / "src"
        cc = shlex.split(os.environ.get("CC", "cc"))
        cflags = shlex.split(os.environ.get("CFLAGS", "-O2"))
        self.success(
            *cc, "-std=c11", *cflags, *flags, "-I", str(src),
            *(str(src / source) for source in sources), "-lm", "-o", name,
        )

    def test_small_ring_transitions(self):
        self.compile("cagraph", "cagraph", "cagraph.c", "ca1dr2.c")
        rule, width = 1687722855, 7
        self.success("./cagraph", str(rule), str(width))
        dot = (self.build / f"graph-rule{rule}-n{width}.dot").read_text()
        edges = re.findall(r"(\d+) -> (\d+);", dot)
        self.assertEqual(len(edges), 1 << width)
        for start, end in edges:
            state = f"{int(start):0{width}b}"
            next_state = ""
            for i in range(width):
                neighborhood = "".join(state[(i + offset) % width] for offset in range(-2, 3))
                next_state += str((rule >> int(neighborhood, 2)) & 1)
            self.assertEqual(int(end), int(next_state, 2), f"state {state}")

    def test_cycles_and_collector(self):
        self.compile("cafindcycles", "cagraph", "ca-findcycles.c", "ca1dr2.c")
        self.assertEqual(self.success("./cafindcycles", "1687722855", "7"), "2\n77\n14\n")
        collector = str(CA / "cagraph/scripts/ca-cycle-stats.pl")
        rows = self.success("perl", collector, "7", "7").splitlines()
        self.assertEqual(len(rows), 80)
        self.assertTrue(any(row.startswith("7,1687722855,77,") for row in rows))

    def test_entropy_of_constant_ring(self):
        self.compile("checkone", "carnd", "check-one.c", "caiterate.c", "entropy_meter.c")
        for steps in (3, 4, 5):
            with self.subTest(steps=steps):
                out = self.success("./checkone", "0", str(steps), "11", "0")
                self.assertTrue(out.endswith("fitness = 0\n"), out)

    def test_checkmany_links_without_optimization(self):
        self.compile("checkmany", "carnd", "check-many.c", "caiterate.c", "entropy_meter.c", flags=("-O0",))
        self.success("./checkmany", "1", "3", "8", "11", "0", "scores.bin", "1")
        self.assertEqual((self.build / "scores.bin").stat().st_size, struct.calcsize("@3f"))

    def test_rank_by_minimum_and_reject_partial_record(self):
        self.compile("nbest", "carnd", "nbest.c")
        (self.build / "a.bin").write_bytes(struct.pack("@3f", 3.99, 3.81, 3.85))
        (self.build / "b.bin").write_bytes(struct.pack("@3f", 3.99, 4.00, 3.85))
        for files in (("b.bin", "a.bin"), ("a.bin", "b.bin")):
            out = self.success("./nbest", "1", "3", *files)
            self.assertEqual(out.splitlines(), ["0 2 3.99", "1 8 3.85", "2 4 3.81"])
        (self.build / "short.bin").write_bytes(b"\0")
        failed = self.command("./nbest", "1", "3", "short.bin")
        self.assertNotEqual(failed.returncode, 0, failed.stdout)
        self.assertIn("Invalid score file size", failed.stderr)

    def test_rng1_exact_budget(self):
        self.compile("rng1", "carnd", "rng1.c", "caiterate.c", "entropy_meter.c")
        self.success("./rng1", "2794871142")
        self.assertEqual((self.build / "out.rnd").stat().st_size, 10 * 1024 * 1024)


if __name__ == "__main__":
    unittest.main()
