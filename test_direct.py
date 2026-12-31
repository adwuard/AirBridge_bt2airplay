"""Exercise the exact C transport from the ESP32 build. Only IPv4 loopback is used."""
from array import array
from contextlib import ExitStack
from pathlib import Path
from types import SimpleNamespace
import math
import re
import select
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
import unittest

PROJECT = Path(__file__).parent / "standalone"
CLIP = PROJECT / "main/tone.raw"
ADDRESS = "127.0.0.1"


class DirectInput(unittest.TestCase):
    def test_embedded_test_tone(self):
        subprocess.run([sys.executable, str(PROJECT / "ui-tools/tone.py"), "--check"], check=True)

    def test_settings_upgrade_and_reboot(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "settings-check"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(PROJECT / "tests"), "-I", str(PROJECT / "main"),
                            str(PROJECT / "main/settings.c"), str(PROJECT / "tests/settings_test.c"),
                            "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_oled_and_single_button(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "controls-check"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(PROJECT / "main"), str(PROJECT / "main/controls.c"),
                            str(PROJECT / "tests/controls_test.c"), "-o", str(binary)], check=True)
            pixels = subprocess.check_output([str(binary)])
            self.assertEqual(len(pixels), 2048)
            self.assertNotEqual(pixels[:1024], pixels[1024:])

    def test_bluetooth_clock_conversion(self):
        with tempfile.TemporaryDirectory() as tmp:
            binary = Path(tmp) / "buffer-check"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(PROJECT / "main"), str(PROJECT / "main/buffer.c"),
                            str(PROJECT / "tests/buffer_test.c"), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    @unittest.skipUnless(shutil.which("node"), "Node required for embedded page test")
    def test_panel_flow(self):
        subprocess.run(["node", str(PROJECT / "tests/panel.js")], check=True)


class DirectTransport(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.sender = Path(tmp.name) / "run"
        cls.fast_sender = Path(tmp.name) / "keepalive"
        cls.fault_sender = Path(tmp.name) / "fault"
        command = ["cc", "-std=c11", "-D_DARWIN_C_SOURCE", "-D_DEFAULT_SOURCE",
                   "-Wall", "-Wextra", "-Werror", "-I", str(PROJECT / "main"),
                   str(PROJECT / "main/raop.c"), str(PROJECT / "tests/host.c")]
        subprocess.run([*command, "-o", str(cls.sender)], check=True)
        # Exercise the real I/O loop with shorter OPTIONS and timeout intervals.
        subprocess.run([*command, "-DRAOP_KEEPALIVE_US=1000000", "-DRAOP_RTSP_TIMEOUT_US=800000",
                        "-o", str(cls.fast_sender)], check=True)
        subprocess.run([*command, "-DRAOP_TEST_UDP", "-I", str(PROJECT / "tests"),
                        "-o", str(cls.fault_sender)], check=True)

    def setUp(self):
        self.stack = ExitStack()
        self.addCleanup(self.stack.close)
        self.prepare_receiver(self, "38")

    def prepare_receiver(self, peer, session):
        peer.session = session
        peer.listener = self.bound(socket.SOCK_STREAM)
        peer.listener.listen(1)
        peer.audio, peer.control, peer.timing = [self.bound(socket.SOCK_DGRAM) for _ in range(3)]

    def bound(self, kind):
        sock = self.stack.enter_context(socket.socket(type=kind))
        sock.bind((ADDRESS, 0))
        sock.settimeout(5)
        return sock

    def start(self, stop=0, clip=CLIP, right=None):
        command = [str(self.sender), str(self.listener.getsockname()[1]), str(clip), str(stop)]
        if right:
            command.append(str(right.listener.getsockname()[1]))
        self.child = self.stack.enter_context(subprocess.Popen(
            command, stdout=subprocess.PIPE, text=True))
        self.accept_receiver(self)

    def accept_receiver(self, peer):
        peer.sock = self.stack.enter_context(peer.listener.accept()[0])
        peer.sock.settimeout(5)
        peer.reader = self.stack.enter_context(peer.sock.makefile("rb"))
        peer.n = 0
        self.assertIn(b"a=rtpmap:96 L16/44100/2", self.request("ANNOUNCE", peer)[1])

    def request(self, method, peer=None):
        peer = peer or self
        first = peer.reader.readline().split()
        self.assertTrue(first)
        self.assertEqual(first[0].decode(), method)
        headers = {}
        while line := peer.reader.readline().strip():
            name, val = line.decode().split(":", 1)
            headers[name.lower()] = val.strip()
        peer.n += 1
        self.assertEqual(int(headers["cseq"]), peer.n)
        if method in ("RECORD", "OPTIONS", "TEARDOWN"):
            self.assertEqual(headers["session"], peer.session)
        if method == "OPTIONS":
            self.assertEqual(first[1], b"*")
        return headers, peer.reader.read(int(headers.get("content-length", 0)))

    def respond(self, status=200, headers="", peer=None):
        peer = peer or self
        wire = (f"RTSP/1.0 {status} Response\r\nCSeq: {peer.n}\r\n"
                f"{headers}Content-Length: 0\r\n\r\n").encode()
        peer.sock.sendall(wire[:13])
        peer.sock.sendall(wire[13:])

    def configure_receiver(self, peer):
        self.respond(peer=peer)
        transport = self.request("SETUP", peer)[0]["transport"]
        peer.tp = int(re.search(r"timing_port=(\d+)", transport)[1])
        peer.cp = int(re.search(r"control_port=(\d+)", transport)[1])
        # Emulate a speaker which waits for the reply before acknowledging SETUP.
        req = bytes([128, 210]) + bytes(22) + b"01234567"
        peer.timing.sendto(req, (ADDRESS, peer.tp))
        reply = peer.timing.recv(40)
        self.assertEqual(len(reply), 32)
        self.assertEqual(reply[1], 211)
        self.assertEqual(reply[8:16], req[24:])
        self.assertGreaterEqual(reply[24:], reply[16:24])
        self.respond(peer=peer, headers=(f"Session: {peer.session};timeout=60\r\n"
                                        "Transport: RTP/AVP/UDP;unicast;"
                                        f"server_port={peer.audio.getsockname()[1]};"
                                        f"control_port={peer.control.getsockname()[1]};timing_port=0\r\n"))

    def record(self, peer, status=200):
        info = self.request("RECORD", peer)[0]["rtp-info"]
        peer.seq, peer.stamp = map(int, re.fullmatch(r"seq=(\d+);rtptime=(\d+)", info).groups())
        self.respond(status, peer=peer)

    def setup_stream(self, stop=0, clip=CLIP):
        self.start(stop, clip)
        self.configure_receiver(self)
        self.record(self)

    def setup_pair(self, clip=CLIP, right_status=200):
        right = SimpleNamespace()
        self.prepare_receiver(right, "72")
        self.start(clip=clip, right=right)
        self.configure_receiver(self)
        self.accept_receiver(right)
        self.configure_receiver(right)
        self.record(self)
        self.record(right, right_status)
        self.assertEqual(self.stamp, right.stamp)
        return right

    def result(self):
        out, _ = self.child.communicate(timeout=3)
        self.assertEqual(self.child.returncode, 0)
        return int(out)

    def test_receiver_requires_authentication(self):
        self.start()
        self.respond(401)
        self.assertEqual(self.result(), 401)
        self.assertFalse(select.select([self.audio], [], [], 0)[0])

    def test_bad_setup_sends_no_audio(self):
        self.start()
        self.respond()
        self.request("SETUP")
        self.respond(headers="Session: 38\r\nTransport: RTP/AVP/UDP;unicast;server_port=0\r\n")
        self.request("TEARDOWN")
        self.assertEqual(self.result(), -1)
        self.assertFalse(select.select([self.audio], [], [], 0)[0])

    def test_immediate_stop(self):
        self.setup_stream(stop=4)
        for _ in range(4):
            self.audio.recv(1500)
        self.request("TEARDOWN")
        self.assertEqual(self.result(), -2)
        self.assertFalse(select.select([self.audio], [], [], 0)[0])

    def receive_packet(self, i, peer=None):
        peer = peer or self
        data = peer.audio.recv(1500)
        self.assertEqual(len(data), 1420)
        seq, stamp = struct.unpack_from("!HI", data, 2)
        self.assertEqual(seq, (peer.seq+i) % 65536)
        self.assertEqual(stamp, (peer.stamp+352*i) % 2**32)
        return data

    def receive_packets(self, first, end):
        for i in range(first, end):
            self.receive_packet(i)

    def test_pair_refusal_closes_both_before_audio(self):
        # Left accepted RECORD, but the right speaker refuses it.
        right = self.setup_pair(right_status=403)
        self.request("TEARDOWN")
        self.request("TEARDOWN", right)
        self.assertEqual(self.result(), 403)
        self.assertFalse(select.select([self.audio, right.audio], [], [], 0)[0])

    def test_pair_channels_clock_and_resends(self):
        # Opposite polarities and an initially silent right channel expose
        # crossed channels, double reads, or independently started fades.
        frames = 257*352 + 17
        raw = array("h")
        expected = [array("h"), array("h")]
        for i in range(frames):
            samples = (24000-i%4096, 0 if i < 1056 else -28000+i%2048)
            raw.extend(samples)
            for side, value in enumerate(samples):
                scaled = int(int(value/4) * min(i, 88200) / 88200)
                expected[side].extend((scaled, scaled))
        tmp = self.stack.enter_context(tempfile.TemporaryDirectory())
        clip = Path(tmp) / "stereo.raw"
        clip.write_bytes(raw.tobytes())
        right = self.setup_pair(clip)
        peers = (self, right)
        self.assertNotEqual(self.tp, right.tp)
        self.assertNotEqual(self.cp, right.cp)
        received = [bytearray(), bytearray()]
        for i in range(math.ceil(frames/352)):
            packets = [self.receive_packet(i, peer) for peer in peers]
            for side, packet in enumerate(packets):
                self.assertEqual(packet[1], 0x60 if i else 0xe0)
                received[side].extend(packet[12:])
            if i == 0:
                sync = self.control.recv(64)
                self.assertEqual(sync, right.control.recv(64))
                self.assertEqual((len(sync), sync[:2]), (20, b"\x90\xd4"))
                self.assertEqual(struct.unpack_from("!I", sync, 16)[0], self.stamp)
                self.assertEqual(struct.unpack_from("!I", sync, 4)[0], (self.stamp-22050) % 2**32)
                start_ntp = struct.unpack_from("!Q", sync, 8)[0]
            if i == 10:
                # Interleave requests. Each speaker must get its own payload
                # and its own timing nonce, even on the same loopback address.
                for side, peer in enumerate(peers):
                    req = struct.pack("!BBHHH", 128, 213, 1, (peer.seq+i) % 65536, 1)
                    peer.control.sendto(req, (ADDRESS, peer.cp))
                    probe = b"\x80\xd2" + bytes(22) + bytes([side+1])*8
                    peer.timing.sendto(probe, (ADDRESS, peer.tp))
                for side, peer in enumerate(peers):
                    reply = peer.timing.recv(40)
                    self.assertEqual((len(reply), reply[1], reply[8:16]), (32, 211, bytes([side+1])*8))
                    self.assertEqual(peer.control.recv(1600), b"\x80\xd6\0\1" + packets[side])
        # The NTP time and the RTP frame anchor must continue to agree.
        for second in (1, 2):
            sync = self.control.recv(64)
            self.assertEqual(sync, right.control.recv(64))
            self.assertEqual((len(sync), sync[:2]), (20, b"\x80\xd4"))
            played, ntp, stamp = struct.unpack_from("!IQI", sync, 4)
            self.assertEqual(played, (stamp-22050) % 2**32)
            elapsed = (ntp-start_ntp) / 2**32
            self.assertAlmostEqual(elapsed, second, delta=0.02)
            self.assertAlmostEqual(elapsed, (stamp-self.stamp) % 2**32 / 44100, delta=0.000002)
        for peer in peers:
            self.request("TEARDOWN", peer)
        self.assertEqual(self.result(), 0)
        self.assertFalse(select.select([self.audio, right.audio], [], [], 0)[0])
        for side in range(2):
            expected[side].byteswap()
            wire = expected[side].tobytes().ljust(len(received[side]), b"\0")
            self.assertEqual(bytes(received[side]), wire)

    def test_udp_congestion_preserves_audio_and_paces_resends(self):
        self.sender = self.fault_sender
        self.setup_stream(stop=190)
        self.assertEqual(self.control.recv(64)[:2], b"\x90\xd4")
        # Both failed first transmissions must arrive in sequence, with no gaps.
        originals = [self.receive_packet(i) for i in range(16)]
        request = struct.pack("!BBHHH", 128, 213, 1, self.seq, len(originals))
        deadline = time.monotonic() + 0.2
        self.control.sendto(request, (ADDRESS, self.cp))
        for i, packet in enumerate(originals):
            self.control.settimeout(max(0.001, deadline-time.monotonic()))
            self.assertEqual(self.control.recv(1600), b"\x80\xd6\0\1" + packet)
            if i == 0:
                # A timing query must still be answered during the burst.
                probe = b"\x80\xd2" + bytes(22) + b"abcdefgh"
                self.timing.sendto(probe, (ADDRESS, self.tp))
                self.timing.settimeout(0.2)
                reply = self.timing.recv(40)
                self.assertEqual((len(reply), reply[1], reply[8:16]), (32, 211, probe[24:]))
        self.assertLess(time.monotonic(), deadline)
        self.receive_packets(16, 190)
        # The second periodic sync encountered ENOMEM. Audio and sync both recover.
        sync = self.control.recv(64)
        self.assertEqual((len(sync), sync[:2]), (20, b"\x80\xd4"))
        self.request("TEARDOWN")
        self.assertEqual(self.result(), -2)
        self.assertFalse(select.select([self.audio, self.control], [], [], 0)[0])

    def start_keepalive(self, stop=0):
        self.sender = self.fast_sender
        self.setup_stream(stop=stop)
        # The first packet due after one second has index 126.
        self.receive_packets(0, 127)
        self.request("OPTIONS")

    def test_fragmented_keepalive_keeps_sending_audio(self):
        self.start_keepalive(stop=270)
        # Make the receiver depend on incoming audio before allowing the
        # response to advance. Each fragment takes more than 150 ms.
        self.audio.settimeout(0.5)
        self.sock.sendall(b"RTSP/1.0 200 OK\r\nCS")
        self.receive_packets(127, 155)
        self.sock.sendall(f"eq: {self.n}\r\nContent-Length: 4\r\n\r\na".encode())
        self.receive_packets(155, 183)
        self.sock.sendall(b"bcd")
        self.receive_packets(183, 253)
        # Cancelling while the next OPTIONS is pending still tears down promptly.
        self.request("OPTIONS")
        self.receive_packets(253, 270)
        self.request("TEARDOWN")
        self.assertEqual(self.result(), -2)

    def test_keepalive_refusal(self):
        self.start_keepalive()
        self.respond(403)
        self.request("TEARDOWN")
        self.assertEqual(self.result(), 403)

    def test_keepalive_incomplete_body_times_out(self):
        self.start_keepalive()
        self.sock.sendall(f"RTSP/1.0 200 OK\r\nCSeq: {self.n}\r\nContent-Length: 2\r\n\r\na".encode())
        self.receive_packets(127, 207)
        self.request("TEARDOWN")
        self.assertEqual(self.result(), -1)

    def test_fade_starts_after_prebuffer_silence(self):
        # Inject silent packets followed by full-scale stereo PCM on loopback only.
        tmp = self.stack.enter_context(tempfile.TemporaryDirectory())
        clip = Path(tmp) / "startup.raw"
        clip.write_bytes(bytes(64*352*4) + struct.pack("<hh", 32767, -32768) * (4*352))
        self.setup_stream(clip=clip)
        for _ in range(64):
            self.assertEqual(self.audio.recv(1600)[12:], bytes(352*4))
        for packet in range(4):
            data = self.audio.recv(1600)[12:]
            for i in range(352):
                frame = packet * 352 + i
                self.assertEqual(struct.unpack_from("!hh", data, 4*i),
                                 (8191 * frame // 88200, -(8192 * frame // 88200)))
        self.request("TEARDOWN")
        self.assertEqual(self.result(), 0)

    def test_preview_and_resend(self):
        self.setup_stream()
        src = array("h", CLIP.read_bytes())
        count = math.ceil(len(src) / (2 * 352))
        start = time.monotonic()
        sync = self.control.recv(64)
        self.assertEqual(sync[:2], bytes([144, 212]))
        self.assertEqual(struct.unpack_from("!I", sync, 16)[0], self.stamp)
        self.assertEqual(struct.unpack_from("!I", sync, 4)[0], (self.stamp-22050) % 2**32)
        audio = bytearray()
        for i in range(count):
            data = self.audio.recv(1600)
            self.assertEqual(len(data), 1420)
            _, typ, seq, stamp = struct.unpack_from("!BBHI", data)
            self.assertEqual(typ, 96 if i else 224)
            self.assertEqual(seq, (self.seq+i) % 65536)
            self.assertEqual(stamp, (self.stamp+352*i) % 2**32)
            if i == 0:
                first = data
            if i in (0, 180):
                # The latter request is beyond the old 128-packet window.
                self.control.sendto(struct.pack("!BBHHH", 128, 213, 1, self.seq, 1), (ADDRESS, self.cp))
                reply = self.control.recv(1600)
                if i == 180:
                    # A one-second time sync shares this socket with retransmits.
                    self.assertEqual((len(reply), reply[:2]), (20, b"\x80\xd4"))
                    reply = self.control.recv(1600)
                self.assertEqual(reply, b"\x80\xd6\0\1" + first)
            audio.extend(data[12:])
        self.assertAlmostEqual(time.monotonic()-start, 6, delta=0.35)
        self.request("TEARDOWN")
        self.assertEqual(self.result(), 0)
        received = array("h", audio)
        received.byteswap()
        expected = array("h", (int(int(sample/4) * min(88200, i//2) / 88200)
                               for i,sample in enumerate(src)))
        self.assertTrue(any(received))
        self.assertEqual(received[:len(src)], expected)
        self.assertFalse(any(received[len(src):]))
        print("RAOP", count, "packets,", len(src)//2, "stereo frames")
