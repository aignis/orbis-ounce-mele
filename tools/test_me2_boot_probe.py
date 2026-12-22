import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import me2_boot_probe


class ProbeHarnessTest(unittest.TestCase):
    def test_stages_nro_invokes_hosrun_and_records_first_guest_event(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            nro = root / "ME2.nro"
            nro.write_bytes(b"synthetic ME2 NRO")
            hosrun = root / "hosrun"
            hosrun.write_bytes(b"synthetic runner")
            qemu = root / "qemu-aarch64-static"
            qemu.write_bytes(b"synthetic qemu")
            out = root / "probe-out"
            completed = mock.Mock(returncode=7, stdout="guest: first boot event\nguest: later error\n")
            with mock.patch.object(me2_boot_probe, "QEMU", qemu), mock.patch.object(
                me2_boot_probe.subprocess, "run", return_value=completed
            ) as run:
                result = me2_boot_probe.run_probe(nro, out, hosrun, timeout=9)

            staged = out / "sdmc" / "switch" / "ME2.nro"
            self.assertEqual(staged.read_bytes(), nro.read_bytes())
            self.assertEqual(result["status"], "EXIT_NONZERO")
            self.assertEqual(result["returncode"], 7)
            self.assertEqual(result["first_output_line"], "guest: first boot event")
            self.assertEqual(json.loads((out / "result.json").read_text())["status"], "EXIT_NONZERO")
            args, kwargs = run.call_args
            self.assertIn(str(hosrun.resolve()), args[0])
            self.assertEqual(kwargs["timeout"], 9)
            self.assertEqual(kwargs["env"]["HOS_ARGV"], "sdmc:/switch/ME2.nro")
            self.assertIn(str(staged), args[0])


if __name__ == "__main__":
    unittest.main(verbosity=2)
