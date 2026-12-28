"""Tests for pipboy_pc.py: python -m unittest discover pc"""
import os
import socket
import tempfile
import unittest

import pipboy_pc as app


class Message(unittest.TestCase):
    def test_only_known_figures_are_sent(self):
        self.assertEqual(app.build_message({"cpu": 23.6, "gpu": None, "up": 0}), b"PIPPC1 cpu=24 up=0")

    def test_fits_in_the_knob_buffer(self):
        full = {k: 99999999 for k in app.KEYS}
        self.assertLess(len(app.build_message(full)), 256)


class Rates(unittest.TestCase):
    def test_first_reading_has_no_rate(self):
        self.assertIsNone(app.Rate().update(5000, 1.0))

    def test_kilobytes_per_second(self):
        r = app.Rate()
        r.update(1000, 1.0)
        self.assertEqual(r.update(5000, 3.0), 2)

    def test_32_bit_counter_wraps(self):
        r = app.Rate()
        r.update(2**32 - 1000, 1.0)
        self.assertEqual(r.update(1000, 2.0), 2)


class Link(unittest.TestCase):
    def setUp(self):
        self.knob = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.knob.bind(("127.0.0.1", 0))
        self.knob.settimeout(1)
        self.link = app.KnobLink(["127.0.0.1"], self.knob.getsockname()[1], search="127.0.0.1")

    def tearDown(self):
        self.link.close()
        self.knob.close()

    def answer(self, text=b"PIPKNOB1"):
        data, who = self.knob.recvfrom(256)
        self.knob.sendto(text, who)
        return data

    def test_finds_the_knob_and_keeps_talking_to_it(self):
        self.assertIsNone(self.link.knob)
        self.link.send(b"one", 0.0)
        self.assertEqual(self.answer(), b"one")
        self.link.listen(0.5, 0.1)
        self.assertEqual(self.link.knob, "127.0.0.1")

    def test_searches_again_when_the_knob_goes_silent(self):
        self.link.send(b"one", 0.0)
        self.answer()
        self.link.listen(0.5, 0.0)
        self.link.send(b"two", app.LOST_S + 0.1)
        self.assertIsNone(self.link.knob)

    def test_calls_the_last_knob_directly_while_searching(self):
        # Wi-Fi drops about half of the broadcasts; direct messages arrive.
        link = app.KnobLink(["127.0.0.1"], self.knob.getsockname()[1], search="127.0.0.2", last="127.0.0.1")
        self.addCleanup(link.close)
        link.send(b"one", 0.0)
        self.assertEqual(self.answer(), b"one")
        link.listen(0.5, 0.1)
        self.assertEqual(link.knob, "127.0.0.1")

    def test_remembers_the_address_between_runs(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, "new", "knob.txt")
            self.assertIsNone(app.load_address(path))
            app.save_address(path, "10.0.0.7")
            self.assertEqual(app.load_address(path), "10.0.0.7")
            with open(path, "w") as f:
                f.write("not an address")
            self.assertIsNone(app.load_address(path))

    def test_ignores_other_answers(self):
        self.link.send(b"one", 0.0)
        self.answer(b"something else")
        self.link.listen(0.2, 0.0)
        self.assertIsNone(self.link.knob)


class RealReadings(unittest.TestCase):
    def test_this_computer(self):
        import time
        r = app.Readings()
        r.read()
        time.sleep(0.3)
        v = r.read()
        self.assertTrue(0 <= v["cpu"] <= 100)
        self.assertTrue(0 < v["ram"] < v["ramt"])
        self.assertGreaterEqual(v["down"], 0)



class Startup(unittest.TestCase):
    def test_command_has_no_window_and_quotes_its_paths(self):
        self.assertEqual(app.startup_command(r"C:\My Python\python.exe", r"C:\Pip-Boy Knob\pc\pipboy_pc.py"),
                         r'"C:\My Python\pythonw.exe" "C:\Pip-Boy Knob\pc\pipboy_pc.py"')

    def test_only_one_at_a_time(self):
        first = app.only_one("PipBoyKnobTest")
        self.assertTrue(first)
        self.assertIsNone(app.only_one("PipBoyKnobTest"))


if __name__ == "__main__":
    unittest.main()
