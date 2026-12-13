import itertools
import math
import struct
import unittest
from unittest.mock import patch

import ms3_simulator


class SimulatorPressureTest(unittest.TestCase):
    def test_sweep_sends_oil_and_fuel_in_separate_dash_fields(self):
        for elapsed, expected_oil in ((math.pi, 550), (3 * math.pi, 500)):
            with self.subTest(expected_oil=expected_oil):
                clock = itertools.chain((0.0,), itertools.repeat(elapsed))
                with (
                    patch.object(ms3_simulator.usb.backend.libusb1, "get_backend", return_value=object()),
                    patch.object(ms3_simulator.can, "Bus"),
                    patch.object(ms3_simulator, "send_frame") as send_frame,
                    patch.object(ms3_simulator, "receive_until", side_effect=StopIteration),
                    patch.object(ms3_simulator.time, "monotonic", side_effect=clock),
                    patch("builtins.print") as output,
                ):
                    with self.assertRaises(StopIteration):
                        ms3_simulator.main()

                frames = {call.args[1]: call.args[2] for call in send_frame.call_args_list}
                self.assertEqual(set(frames), {0x5E8, 0x5EB})
                self.assertEqual(
                    struct.unpack(">hhhBB", frames[0x5EB]),
                    (142, expected_oil, 435, 0, 0),
                )
                status = " ".join(str(call.args[0]) for call in output.call_args_list)
                self.assertIn(f"Oil={expected_oil / 10:5.1f} PSI", status)
                self.assertIn("Fuel= 43.5 PSI", status)


if __name__ == "__main__":
    unittest.main()
