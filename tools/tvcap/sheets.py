"""Turn the PPM contact sheets the DOS grabber wrote into PNGs (one per channel, plus an index)."""
import sys, pathlib
from PIL import Image

out = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/tvcap")
ppms = sorted(out.glob("M*.PPM"))
if not ppms:
    sys.exit("no PPM sheets found in %s" % out)
for p in ppms:
    im = Image.open(p)
    im.resize((im.width * 2, im.height * 2), Image.NEAREST).save(p.with_suffix(".png"))
    print(p.with_suffix(".png").name, im.size)
print("%d sheets" % len(ppms))
