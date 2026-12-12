"""Register the generated PC painting to the DOS overlay coordinates."""
from pathlib import Path
import json
import hashlib
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'tools/codex_art'
PC = ROOT / 'assets/source/pc'
before = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in PC.iterdir() if p.is_file() and p.name not in ('pc_desk.png', 'pc_layout.json')}
raw = Image.open(OUT / 'generated_pc_v2/raw.png').convert('RGBA')
canvas = Image.new('RGBA', (800, 600))

def patch(box, dest, opaque=False):
    p = raw.crop(box).resize((dest[2]-dest[0],dest[3]-dest[1]), Image.Resampling.LANCZOS)
    a = np.array(p)
    a[:,:,3] = 255 if opaque else np.where(a[:,:,3] >= 220,255,0)
    a[a[:,:,3] == 0] = 0
    canvas.alpha_composite(Image.fromarray(a), dest[:2])

# Empty oak sampled from the left of the generated keyboard; preserve the lip.
patch((2,755,147,1055),(0,456,800,588),True)
patch((0,1058,1448,1086),(0,588,800,600),True)

# Register the monitor in nine pieces so the glass and outside bezel both fit.
sx = [244,318,1129,1200]
dx = [134,160,640,666]
sy = [12,64,507,582]
dy = [8,36,340,372]
for j in range(3):
    for i in range(3):
        patch((sx[i],sy[j],sx[i+1],sy[j+1]),(dx[i],dy[j],dx[i+1],dy[j+1]))

# Printer is behind the case; no generated background is included.
patch((0,600,238,786),(0,372,115,462))
patch((244,600,1211,790),(118,372,682,466))
patch((154,817,1149,1048),(128,482,596,592))
# Cable and mouse, independently registered.
patch((1157,791,1241,881),(645,465,672,501))
patch((1167,870,1300,1031),(612,494,690,590))

d = ImageDraw.Draw(canvas)
# Replace the generated display surround as well as its interior, so there is
# no second, wider dark aperture left behind the registered 34-pixel window.
d.rectangle((587,389,633,414), fill=(180,161,135,255))
d.line((588,390,632,390),fill=(224,201,169,255))
d.rectangle((588,389,625,412),outline=(112,91,69,255))
d.line((589,412,626,412),fill=(225,201,168,255))
layout = {
    'screen':[160,36,480,304],
    'drive_slot':[369,428,103,6],
    'drive_led':[371,438,8,3],
    'power_button':[600,427,31,22],
    'power_lamp':[643,435,15,5],
    'turbo_button':[541,396,19,17],
    'turbo_led':[569,400,9,4],
    'speed_display':[590,391,34,20],
    'hdd_led':[648,400,9,4],
    'printer_paper_slot':[22,386,80,7],
    'disk_area':[700,462,100,138],
    'keyboard':[128,482,468,110],
    'mouse':[612,494,78,96],
    'case':[118,372,564,94],
}
def flat(name, color):
    x,y,w,h=layout[name]
    d.rectangle((x,y,x+w-1,y+h-1),fill=(*color,255))

# Runtime apertures have no reflections, numerals, or gradients.
flat('screen',(16,24,16))
flat('speed_display',(24,6,6))
for name in ('drive_led','turbo_led','hdd_led'):
    flat(name,(30,20,15))

# Resolve all partial alpha and remove unassociated RGB outside the cutout.
a=np.array(canvas)
a[:,:,3]=np.where(a[:,:,3]>=128,255,0)
a[a[:,:,3]==0]=0
canvas=Image.fromarray(a)
canvas.save(PC / 'pc_desk.png')
(PC / 'pc_layout.json').write_text(json.dumps(layout,indent=2)+'\n')
room=Image.open(ROOT / 'build/ref/room_lit.png').convert('RGBA').resize((800,600),Image.Resampling.LANCZOS)
Image.alpha_composite(room,canvas).convert('RGB').save(OUT/'preview_pc_v2.png')
assert canvas.size==(800,600) and canvas.mode=='RGBA'
assert set(np.unique(a[:,:,3]))=={0,255}
for name,color in [('screen',(16,24,16)),('speed_display',(24,6,6))]:
    x,y,w,h=layout[name]
    assert np.all(a[y:y+h,x:x+w,:3]==color)
    assert np.all(a[y:y+h,x:x+w,3]==255)
assert np.all(a[466:,:,3]==255)
assert np.all(a[:350,:130,3]==0) and np.all(a[:450,700:,3]==0)
assert before=={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in PC.iterdir() if p.is_file() and p.name in before}
report={'layout':layout,'alpha_values':np.unique(a[:,:,3]).tolist(),'opaque_pixels':int(np.count_nonzero(a[:,:,3])),'other_pc_files_unchanged':True,'screen_flat':True,'speed_display_flat':True}
(OUT/'pc_v2_validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
