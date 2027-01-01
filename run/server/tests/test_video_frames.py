from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import av
from PIL import Image

from generator.video_frames import duration_ms, poster_frame


class VideoFrames(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.clip = Path(directory.name) / "test.mp4"
        # 每帧 250 毫秒。黄、绿两帧含图案，其他帧均为纯色。
        with av.open(str(self.clip), "w") as container:
            stream = container.add_stream("mpeg4", rate=4)
            stream.width, stream.height = 64, 32
            stream.pix_fmt = "yuv420p"
            for color in ("black", "white", "red", "yellow", "blue", "green", "red", "purple"):
                image = Image.new("RGB", (64, 32), color)
                if color in ("yellow", "green"):
                    image.paste("white", (4, 4, 20, 20))
                container.mux(stream.encode(av.VideoFrame.from_image(image)))
            container.mux(stream.encode())

    def test_capture_uses_frame_covering_timestamp(self):
        self.assertEqual(duration_ms(self.clip), 2000)
        first = poster_frame(self.clip, 0, False, 1280)
        self.assertEqual(first.size, (64, 32))
        self.assertEqual(first.getpixel((0, 0)), (0, 0, 0))
        self.assertGreater(min(poster_frame(self.clip, 499, False, 1280).getpixel((0, 0))), 245)
        red = poster_frame(self.clip, 500, False, 32)
        self.assertEqual(red.size, (32, 16))
        self.assertGreater(red.getpixel((0, 0))[0], 245)
        self.assertLess(red.getpixel((0, 0))[1], 10)

    def test_skip_solid_checks_every_frame_from_requested_time(self):
        for start, expected in [(0, 750), (740, 750), (760, 750), (1000, 1250), (1500, 1500)]:
            with self.subTest(start=start):
                actual = poster_frame(self.clip, start, True, 1280)
                self.assertEqual(actual, poster_frame(self.clip, expected, False, 1280))
