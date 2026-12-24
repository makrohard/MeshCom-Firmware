"""Proofs of what a link line gives, on real nodes: a check runs meshes/hidden3.mesh and reads the
run's air.log and the nodes' output; a control is the same mesh with one value or one link changed."""
import re
import unittest

import air_runner

HIDDEN3 = (air_runner.OURS / "meshes/hidden3.mesh").read_text(encoding="utf-8")


def delays_us(log, sender, receiver):
    """For every frame of `sender` that `receiver` got: the microseconds from the end of the frame at the
    sender (its TX line's time plus its time on air) to the RX line of the receiver."""
    ends, delays = {}, []
    for line in log:
        time_us, what, node, *more = line.split()  # more[0] of a TX or RX line is the frame's number
        if what == "TX" and node == sender:
            ends[more[0]] = int(time_us) + int(next(word[7:] for word in more if word.startswith("toa_us=")))
        elif what == "RX" and node == receiver and f"from={sender}" in more:
            delays.append(int(time_us) - ends[more[0]])
    return delays


def text_frame(log, sender):
    """Of the frame in which `sender` puts its own text on the air (the mesh file's "hello from <sender>"):
    its number, its first and its last microsecond."""
    letters = f"hello from {sender}".encode().hex()
    line = next(line for line in log if f" TX {sender} " in line and letters in line)
    number, start_us = line.split()[3], int(line.split()[0])
    return number, start_us, start_us + int(re.search(r" toa_us=(\d+) ", line).group(1))


class Links(air_runner.Mesh):
    def air_log(self, text):
        """air.log of one run of the mesh `text`, as lines. The run itself must pass."""
        code, said = self.run_mesh(text)
        self.assertEqual(code, 0, said)
        return (self.work / "mesh/run/air.log").read_text(encoding="utf-8").splitlines()

    def test_a_frame_arrives_later_by_the_delay_of_its_link(self):
        log = self.air_log(HIDDEN3)
        for sender, receiver, delay_us in (("A", "B", 250000), ("B", "A", 250000), ("C", "B", 0), ("B", "C", 0)):
            with self.subTest(f"{sender} to {receiver}"):
                delays = delays_us(log, sender, receiver)
                self.assertTrue(delays, "no frame arrived on this link")
                self.assertEqual(set(delays), {delay_us})

    def test_without_the_delay_in_the_file_the_frames_arrive_at_once(self):
        text = air_runner.changed("link A > B delay=250 ", "link A > B delay=0 ", HIDDEN3)
        log = self.air_log(text)
        self.assertEqual(set(delays_us(log, "A", "B")), {0})
        self.assertEqual(set(delays_us(log, "B", "A")), {250000})

    def test_another_signal_value_in_the_file_shows_in_what_the_receiver_gets(self):
        text = air_runner.changed("link B > A delay=250 rssi=-97 snr=3", "link B > A delay=250 rssi=-96 snr=3", HIDDEN3)
        code, said = self.run_mesh(text)
        self.assertEqual(code, 1, said)
        self.assertIn("FAIL expect 1+ air.log RX A from=B rssi_cdbm=-9700 snr_cdb=300   (found 0)", said)
        self.assertIn("ok   expect 1+ air.log RX B from=A rssi_cdbm=-8300 snr_cdb=700", said)
        log = (self.work / "mesh/run/air.log").read_text(encoding="utf-8")
        self.assertNotIn("rssi_cdbm=-9700", log)
        self.assertIn(" from=B rssi_cdbm=-9600 snr_cdb=300", log)
        # The node shows what the air gave it: A's list of heard stations has the other value too.
        self.assertIn("FAIL expect 1 A.out [MH] call=XX0AB-1 rssi=-97dBm snr=3dB   (found 0)", said)
        heard = [line for line in (self.work / "mesh/run/A.out").read_text().splitlines() if "[MH] call=" in line]
        self.assertEqual(len(heard), 1, heard)
        self.assertIn(" rssi=-96dBm snr=3dB ", heard[0])

    def test_two_senders_hidden_from_each_other_collide_at_the_node_between_them(self):
        log = self.air_log(HIDDEN3)
        (a, a_start, a_end), (c, c_start, c_end) = text_frame(log, "A"), text_frame(log, "C")
        # First the overlap itself, at B: A's frame is there 250000 us later (the delay of the link A > B),
        # C's at once. Should a later firmware send at other times, this line fails.
        self.assertTrue(a_start + 250000 < c_end and c_start < a_end + 250000, "the two texts must overlap at B")
        for number, sender in ((a, "A"), (c, "C")):
            lost = [line for line in log if f" LOST B {number} from={sender} why=collision" in line]
            self.assertEqual(len(lost), 1, f"{sender}'s text at B")
            self.assertFalse([line for line in log if f" RX B {number} " in line])

    def test_two_senders_that_hear_each_other_do_not_collide(self):
        # Control: with a link between A and C, C finds the channel busy, waits, and B gets both texts.
        link = "link C B rssi=-83 snr=7\n"
        code, said = self.run_mesh(air_runner.changed(link, link + "link A C rssi=-90 snr=5\n", HIDDEN3))
        self.assertEqual(code, 1, said)  # of the file's expects these two fail, as A and C now hear each other
        self.assertEqual(len(re.findall(r"^FAIL expect 0 air\.log RX [AC] from=[AC] ", said, re.M)), 2, said)
        self.assertEqual(said.count("FAIL "), 3, said)  # the two and the last line: nothing else failed
        log = (self.work / "mesh/run/air.log").read_text(encoding="utf-8").splitlines()
        (a, _, a_end), (c, c_start, _) = text_frame(log, "A"), text_frame(log, "C")
        self.assertTrue([line for line in log if " BUSY C " in line and line.endswith(f" hears={a}")],
                        "C must find the channel busy by A's text")
        self.assertGreater(c_start, a_end)
        for number in (a, c):
            self.assertEqual(len([line for line in log if f" RX B {number} " in line]), 1)


if __name__ == "__main__":
    unittest.main()
