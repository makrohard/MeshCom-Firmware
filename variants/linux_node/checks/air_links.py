"""Proofs of what a link line gives, on real nodes: a check runs meshes/hidden3.mesh and reads the
run's air.log; a control is the same mesh with one value changed, which must show in the log."""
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

if __name__ == "__main__":
    unittest.main()
