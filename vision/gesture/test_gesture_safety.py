import unittest
from unittest.mock import Mock, patch
from gesture_predict import SerialController


class SafetyTest(unittest.TestCase):
    def setUp(self):
        self.c = SerialController()
        self.port = self.c.connection = Mock()
        self.port.write.return_value = 1

    def hold(self, gesture):
        for _ in range(10):
            self.c.update([gesture])

    def prepare(self):
        self.hold("OPEN")
        self.c.arm()

    def test_locked(self):
        self.hold("FIST")
        self.c.arm()
        self.c.update([])
        self.hold("FIST")
        self.port.write.assert_not_called()

    def test_expiry(self):
        self.prepare()
        self.c.armed_until -= 4
        self.hold("FIST")
        self.port.write.assert_called_once_with(bytes([3]))

    def test_stop_and_lock(self):
        for names in ([], ["UNKNOWN"], ["OPEN"], ["FIST", "FIST"]):
            with self.subTest(names=names):
                self.setUp()
                self.prepare()
                self.hold("FIST")
                self.c.update(names)
                self.hold("FIST")
                self.assertEqual([x.args[0][0] for x in self.port.write.call_args_list], [3,7,3])

    def test_right_exit(self):
        self.hold("V_SIGN")
        self.prepare()
        self.hold("FIST")
        self.c.close()
        self.assertEqual([x.args[0][0] for x in self.port.write.call_args_list], [3,8,3])


class TimedTest(unittest.TestCase):
    def setUp(self):
        from gesture_predict import GestureController
        self.c = GestureController()
        self.port = self.c.connection = Mock()
        self.port.write.return_value = 1
        self.now = 0
        self.fps = 30

    def hold(self, name, seconds):
        for _ in range(round(seconds*self.fps)+1):
            self.c.observe([name], (.4,.4,.15), self.now)
            self.now += 1/self.fps

    def commands(self):
        return [call.args[0][0] for call in self.port.write.call_args_list]

    def test_fps(self):
        for fps in (10, 15, 30, 60):
            with self.subTest(fps=fps):
                self.setUp()
                self.fps = fps
                self.hold("FIST", 1)
                self.hold("OPEN", .7)
                self.hold("V_SIGN", .7)
                self.hold("FIST", .2)
                self.assertEqual(self.commands(), [3])
                self.hold("FIST", .5)
                self.c.observe([], None, self.now)
                self.hold("FIST", 1)
                self.assertEqual(self.commands(), [3,8,3])

    def test_lock(self):
        for event in ("gap", "jump", "timeout", "multi", "invalid"):
            with self.subTest(event=event):
                self.setUp()
                self.hold("OPEN", .7)
                if event == "gap":
                    self.now += .4
                elif event == "jump":
                    self.c.observe(["FIST"], (.9,.4,.15), self.now)
                elif event == "timeout":
                    self.hold("OPEN", 6)
                elif event == "multi":
                    self.c.observe(["OPEN","FIST"], None, self.now)
                else:
                    self.hold("UNKNOWN", .5)
                self.hold("FIST", 1)
                self.assertEqual(self.commands(), [3])

    def test_stop(self):
        self.hold("OPEN", .6)
        self.hold("FIST", .6)
        self.hold("OPEN", 0)
        self.assertEqual(self.commands(), [3,7,3])
        self.hold("FIST", .6)
        self.assertEqual(self.commands(), [3,7,3])

    def test_transition_at_camera_rate(self):
        self.fps = 29.6
        self.hold("OPEN", .7)
        self.hold("POINT_RIGHT", .15)
        self.hold("FIST", .5)
        self.assertEqual(self.commands(), [3, 7])

    def test_blocked_before_deadline(self):
        self.fps = 29.6
        self.c.log = Mock()
        self.hold("OPEN", 3.25)
        deadline = self.c.armed_until
        self.hold("THUMB_UP", .35)
        self.hold("FIST", .5)
        self.assertLess(self.now, deadline)
        self.assertEqual(self.commands(), [3])
        self.assertIn("BLOCKED FIST | THUMB_UP held", self.c.log.call_args.args[0])
