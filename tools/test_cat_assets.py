"""Checks for patch erasure, registration and approved feeding timing."""
import json
import unittest
from pathlib import Path
import numpy as np
from build_cat import compose, contrast_fur, CAT_SIZE, CAT_SCALE

ROOT = Path(__file__).resolve().parents[1] / 'assets/source/cat_v2'


class CatAssets(unittest.TestCase):
    def test_sleeping_face_stays_fixed(self):
        from PIL import Image
        faces = []
        for im, _ in compose(ROOT / 'sleep/96', 'sleep_breathe_ear'):
            out = contrast_fur(im.resize((CAT_SIZE, CAT_SIZE), Image.Resampling.NEAREST), True)
            # Cheek, eyelids and muzzle; the intentionally moving ear tip is
            # at x=86..90, outside this fixed facial region.
            faces.append(np.asarray(out)[78*CAT_SCALE:90*CAT_SCALE, 70*CAT_SCALE:85*CAT_SCALE])
        for face in faces[1:]:
            self.assertTrue(np.array_equal(faces[0], face))

    def test_all_source_clips_compose(self):
        for family in ('active', 'sleep', 'transitions'):
            root = ROOT / family / '96'
            meta = json.loads((root / 'animations.json').read_text())
            for name, anim in meta['animations'].items():
                frames = list(compose(root, name))
                self.assertEqual(len(frames), len(anim['durations_ms']))
                for im, pivot in frames:
                    self.assertEqual(im.size, (96, 96))
                    self.assertTrue(set(np.unique(np.asarray(im)[:, :, 3])) <= {0, 255})
                    self.assertTrue(0 <= pivot[0] <= 96 and 0 <= pivot[1] <= 96)

    def test_patch_rectangles_replace_transparent_pixels(self):
        root = ROOT / 'active/96'
        meta = json.loads((root / 'animations.json').read_text())
        from PIL import Image
        for name, anim in meta['animations'].items():
            for (im, _), keys in zip(compose(root, name), anim['frames']):
                # Last patch owns its rectangle, including zero-alpha erasures.
                if not keys:
                    continue
                p = meta['patches'][keys[-1]]
                actual = im.crop((p['x'], p['y'], p['x'] + p['w'], p['y'] + p['h']))
                expected = Image.open(root / p['png']).convert('RGBA')
                self.assertTrue(np.array_equal(np.asarray(actual), np.asarray(expected)))

    def test_feeding_runtime_uses_source_timing(self):
        meta = json.loads((ROOT / 'active/96/animations.json').read_text())
        ms = meta['animations']['ground_eat']['durations_ms']
        code = (ROOT.parents[2] / 'src/props.c').read_text()
        self.assertIn('{' + ','.join(map(str, ms)) + '}', code)
        self.assertEqual(sum(ms), 2320)

    def test_frames_fit_runtime_dirty_rectangle(self):
        from PIL import Image
        for family, clip in [('active', 'walk'), ('active', 'run'),
                             ('active', 'ground_eat'), ('transitions', 'lie_down'),
                             ('transitions', 'turn_circle')]:
            for im, pivot in compose(ROOT / family / '96', clip):
                im = im.resize((CAT_SIZE, CAT_SIZE), Image.Resampling.NEAREST)
                x0, y0, x1, y1 = im.getchannel('A').getbbox()
                px, py = round(pivot[0] * CAT_SCALE), round(pivot[1] * CAT_SCALE)
                self.assertGreaterEqual(x0 - px, -120)
                self.assertGreaterEqual(y0 - py, -150)
                self.assertLessEqual(x1 - px, 120)
                self.assertLessEqual(y1 - py, 8)


if __name__ == '__main__':
    unittest.main()
