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
