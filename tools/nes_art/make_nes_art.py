"""Original DES cartridge pixel art. Run with: py tools/nes_art/make_nes_art.py.

All source pixels are placed on the native grid, without antialiasing or noise.
Character maps use '.' for transparent black; opaque pixels use the exact DES
palette. Frame order and registration follow docs/ART_REQUESTS.md section 1.
Only assets/source/nes and tools/nes_art are written.
"""
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'assets/source/nes'
HERE = Path(__file__).resolve().parent
OUT.mkdir(parents=True, exist_ok=True)
RGB = [(0,0,0),(18,22,70),(92,148,252),(252,252,252),
       (176,180,196),(220,40,20),(130,20,10),(20,170,40),
       (0,84,24),(140,82,30),(252,190,150),(248,216,20),
       (248,124,30),(30,90,240),(90,210,252),(150,70,210)]
# K black, N night, S sky, W white, L grey, R red, D dark red,
# G green, H dark green, B blue (brown is 'b'), A skin, Y yellow,
# O orange, C cyan, P purple. Assign explicitly to avoid ambiguous initials.
KEY = {'K':RGB[0], 'N':RGB[1], 'S':RGB[2], 'W':RGB[3],
       'L':RGB[4], 'R':RGB[5], 'D':RGB[6], 'G':RGB[7],
       'H':RGB[8], 'b':RGB[9], 'A':RGB[10], 'Y':RGB[11],
       'O':RGB[12], 'B':RGB[13], 'C':RGB[14], 'P':RGB[15]}

def color(k):
    return (*KEY[k],255)

def sprite(rows, size=(16,16)):
    assert len(rows) == size[1], (len(rows),size)
    im = Image.new('RGBA',size,(0,0,0,0))
    for y,row in enumerate(rows):
        assert len(row) <= size[0], (y,row)
        for x,k in enumerate(row):
            if k != '.': im.putpixel((x,y),color(k))
    return im

ART = {}
def save(name, frames):
    if isinstance(frames,Image.Image): im=frames
    else:
        w,h=frames[0].size
        assert all(f.size==(w,h) for f in frames)
        im=Image.new('RGBA',(w*len(frames),h),(0,0,0,0))
        for i,f in enumerate(frames): im.paste(f,(i*w,0))
    im.save(OUT/name)
    ART[name]=im

# A pointed floppy cap, projecting nose and square beard distinguish this
# compact Santa. Boots share the y=15 baseline in all five small poses.
HEAD = [
    '......KKKK......',
    '.....KRRRRK.....',
    '....KRRRRRRKWK..',
    '....KWWWWWWKWWK.',
    '....KAAAKAAK.K..',
    '....KAAAKAAAK...',
    '....KWWAAWWWK...',
    '.....KWWWWWK....',
]
TORSO = [
    '....KDRWWRRK....',
    '...KRRRWWRRRAK..',
    '...KWRRWWRRKWK..',
    '....KKKKYKKK....',
    '....KRRWWRRK....',
]
LEGS = [
    ['....KDDK.KDDK...','...KKKK..KDDK...','...KKKK..KKKKK..'],
    ['.....KDDDDK.....','.....KDKDDK.....','.....KKKKKKK....'],
    ['....KDDK.KDDK...','....KDDK..KKKK..','...KKKKK..KKKK..'],
    ['...KDDK...KDDK..','..KKKKK....KDDK.','..KKKK.....KKKK.'],
    ['...KDDK..KDDK...','..KDDK....KDDK..','.KKKKK....KKKKK.'],
]
smalls=[]
bigs=[]
for pose in range(5):
    head=HEAD.copy(); torso=TORSO.copy()
    if pose==3:
        torso[0]='..KWKDRWWRRK....'
        torso[1]='..KARKRWWRRRK...'
        torso[2]='...KKRRWWRRKWK..'
    if pose==4:
        head[4]='....KAAAKAAK.K..'
        head[5]='....KAAKAKAAK...'
        torso[1]='.KWKRRRWWRRKAWK.'
        torso[2]='.KARKRRWWRRKKWK.'
    smalls.append(sprite(head+torso+LEGS[pose]))
    # Eight authored rows extend the cap, beard, coat and trouser proportions.
    tall = head[:2]+['....KDRRRRRK....']+head[2:7]+[
        '....KLWWWWWK....','.....KWWWWWK....',
        '.....KWWWWK.....','....KDRWWRRK....',
        '...KDRRWWRRRK...']+torso+[
        '....KDRWWRRK....','....KDRRRRRK....','....KDDK.KDDK...']+LEGS[pose]
    bigs.append(sprite(tall,(16,24)))
save('santa_16x16.png',smalls)
save('santabig_16x24.png',bigs)

snowhead=[
    '......KKKKK.....','.....KPPPPPK....','....KKKKKKKKK...',
    '.....KWWWWWK....','.....KKWWKWK....','...KOOOWWWWK....',
    '....KKWWKKWK....','.....KLLLLWK....','....KRRRRRRRK...',
    '...KbKWLWWWWbK..','..Kb.KWWWKWWWK..','.....KWWWWWWWK..',
    '.....KLWWKWWWK..']
save('snowman_16x16.png',[
    sprite(snowhead+['....KLLLWWWWWK..','....KLLLLWWWK...','.....KKKKKKKK...']),
    sprite(snowhead+['....KLLLWWWWWK..','...KLLLWWWWWK...','...KKKKK.KKKKK..'])])
penguin=[
    '......KKKK......','.....KNNNNK.....','....KNNNNNNK....',
    '....KWWNNNNK....','....KWKNNNNK....','..KOOOWNNNNK....',
    '...KKWWNNNNNK...','....KWWWWNNNNK..','....KWWWWWNNNK..',
    '...KNWWWWWNNNK..','...KNWWWWWNNK...','....KWWWWWNNK...',
    '....KLLWWLNK....']
save('penguin_16x16.png',[
    sprite(penguin+['.....KKKKKK.....','...KOOOKOOK.....','...KKKK.KKK.....']),
    sprite(penguin+['.....KKKKKK.....','....KOOKOOOK....','....KKK.KKKK....'])])
save('cocoa.png',sprite([
    '.....L...L......','....W...W.......','.....W...W......','................',
    '...KKKKKKKKK....','..KbbbbbbbbbK...','..KOWWWWWWWOKKK.',
    '..KRWWWWWWWOK.WK','..KRWWRRRWWOK.WK','..KRWWRWRWWOK.WK',
    '..KRWWRRRWWOKKK.','..KRWWWWWWWOK...','..KDRRRRRRROK...',
    '...KDDDDDDDK....','....KKKKKKK.....','................']))

def tile(bg): return Image.new('RGBA',(16,16),color(bg))
def rect(d,box,k): d.rectangle(box,fill=color(k))
def line(d,points,k,width=1): d.line(points,fill=color(k),width=width)

def terrain(cave=False):
    result=[]
    # Rock boundaries repeat at tile edges; no random texture or dithering.
    for snowy in (True,False):
        im=tile('N' if cave else 'D'); d=ImageDraw.Draw(im)
        for x,y,w in [(0,5,6),(9,3,7),(4,11,8),(13,13,5),(-3,14,5)]:
            d.polygon([(x,y),(x+w-2,y-1),(x+w,y+2),(x+w-2,y+4),(x,y+3)],fill=color('P' if cave else 'b'))
            line(d,[(x,y),(x+w-2,y-1)],'S' if cave else 'O')
        if snowy:
            d.polygon([(0,0),(15,0),(15,3),(12,3),(12,5),(9,5),(9,3),(5,3),(5,4),(2,4),(2,3),(0,3)],fill=color('W'))
            line(d,[(0,4),(1,4),(2,5),(5,5),(5,4),(8,4),(8,6),(12,6),(13,4),(15,4)],'C' if cave else 'L')
        result.append(im)
    # Iced gingerbread / blue ice masonry.
    im=tile('N' if cave else 'D'); d=ImageDraw.Draw(im)
    for x,y,w in [(0,0,7),(9,0,7),(-4,8,7),(5,8,7),(14,8,7)]:
        rect(d,(x,y+1,x+w-1,y+6),'B' if cave else 'b')
        line(d,[(x,y+1),(x+w-1,y+1)],'C' if cave else 'W')
        if cave: line(d,[(x+2,y+2),(x+4,y+4)],'S')
        else: rect(d,(x+2,y+4,x+2,y+4),'O')
    result.append(im)
    im=tile('K'); d=ImageDraw.Draw(im)
    rect(d,(1,1,14,14),'B' if cave else 'R'); rect(d,(2,2,13,3),'S' if cave else 'O')
    rect(d,(7,1,8,14),'C' if cave else 'Y'); rect(d,(1,7,14,8),'C' if cave else 'Y')
    line(d,[(7,6),(4,5),(4,3),(6,3),(8,6),(10,3),(12,3),(12,5),(9,6)],'W')
    result.append(im)
    im=tile('N' if cave else 'D'); d=ImageDraw.Draw(im)
    rect(d,(1,1,14,14),'S' if cave else 'b'); rect(d,(3,3,12,12),'B' if cave else 'D')
    line(d,[(3,12),(12,12),(12,3)],'N' if cave else 'b')
    for x,y in [(2,2),(13,2),(2,13),(13,13)]: rect(d,(x,y,x,y),'C' if cave else 'O')
    result.append(im)
    im=tile('N' if cave else 'K'); d=ImageDraw.Draw(im)
    rect(d,(1,1,14,14),'B' if cave else 'L'); rect(d,(2,2,13,3),'C' if cave else 'W')
    d.polygon([(2,13),(12,13),(13,4),(10,5),(8,10)],fill=color('S' if cave else 'N'))
    line(d,[(5,1),(6,5),(4,8),(6,10),(6,14)],'N' if cave else 'K')
    result.append(im)
    for capped in (False,True):
        for right in (False,True):
            im=tile('N' if cave else 'D'); d=ImageDraw.Draw(im)
            for y in range(0,16,5):
                for x in range(-8 if (y//5)%2 else 0,16,9):
                    rect(d,(x+1,y+1,x+8,y+4),'B' if cave else 'R')
                    line(d,[(x+1,y+1),(x+7,y+1)],'S' if cave else 'O')
            rect(d,(15 if right else 0,0,15 if right else 0,15),'N' if cave else 'K')
            if capped:
                rect(d,(0,0,15,2),'W'); rect(d,(0,3,15,3),'C' if cave else 'L')
                rect(d,(3 if right else 10,3,4 if right else 11,5),'W')
            result.append(im)
    result.append(sprite([
        '......KKKKK.....','.....KWWWWWK....','....KWWRRRWWK...',
        '....KWRKKKRWK...','....KWWK.KWWK...','....KRRK.KRRK...',
        '....KWWK..KK....','....KWWK........','....KRRK........',
        '....KWWK........','....KWWK........','....KRRK........',
        '....KWWK........','....KWWK........','.....KK.........','................']))
    if cave:
        cane=result[-1]
        for y in range(16):
            for x in range(16):
                if cane.getpixel((x,y))==color('R'): cane.putpixel((x,y),color('C'))
    return result
save('tiles_16x16.png',terrain())
save('cave_16x16.png',terrain(True))

# Original hand-specified 5x7 lettering; never a platform-holder's logo/font.
FONT={
 'A':['01110','10001','10001','11111','10001','10001','10001'],
 'D':['11110','10001','10001','10001','10001','10001','11110'],
 'E':['11111','10000','10000','11110','10000','10000','11111'],
 'I':['11111','00100','00100','00100','00100','00100','11111'],
 'M':['10001','11011','10101','10101','10001','10001','10001'],
 'N':['10001','11001','11001','10101','10011','10011','10001'],
 'S':['01111','10000','10000','01110','00001','00001','11110'],
 'T':['11111','00100','00100','00100','00100','00100','00100'],
 'R':['11110','10001','10001','11110','10100','10010','10001'],
 'Y':['10001','10001','01010','00100','00100','00100','00100'],
 'X':['10001','10001','01010','00100','01010','10001','10001'],
 '4':['00010','00110','01010','10010','11111','00010','00010'],
 '1':['00100','01100','00100','00100','00100','00100','01110'],
 '2':['01110','10001','00001','00010','00100','01000','11111'],
 '0':['01110','10001','10011','10101','11001','10001','01110'],
 '6':['00110','01000','10000','11110','10001','10001','01110'],
 '-':['00000','00000','00000','11111','00000','00000','00000'],
 ' ':['00000']*7}
def lettering(im,text,y,k,scale=1):
    width=(len(text)*6-1)*scale
    x=(im.width-width)//2
    d=ImageDraw.Draw(im)
    for ch in text:
        for yy,row in enumerate(FONT[ch]):
            for xx,p in enumerate(row):
                if p=='1': rect(d,(x+xx*scale,y+yy*scale,x+(xx+1)*scale-1,y+(yy+1)*scale-1),k)
        x+=6*scale

title=Image.new('RGBA',(256,224),color('N')); d=ImageDraw.Draw(title)
# Sparse, deliberately placed stars live outside the reserved menu rectangle.
for x,y in [(9,10),(33,6),(72,11),(182,7),(222,13),(246,32),(14,65),(241,83),(9,119),(246,140),(25,155),(194,158),(70,157)]:
    rect(d,(x,y,x,y),'W')
for x,y in [(18,29),(237,55)]:
    line(d,[(x-2,y),(x+2,y)],'S'); line(d,[(x,y-2),(x,y+2)],'W')
lettering(title,'DANDY',8,'C',2)
lettering(title,'ENTERTAINMENT SYSTEM',27,'L')
lettering(title,'XMAS 4-IN-1',40,'Y',2)
# Moon and village lie below the menu; the sky rectangle is completely solid.
d=ImageDraw.Draw(title)
d.polygon([(0,183),(15,177),(34,180),(53,172),(77,179),(99,175),(125,181),(153,174),(180,177),(206,171),(235,178),(255,173),(255,223),(0,223)],fill=color('S'))
d.polygon([(0,199),(30,194),(60,199),(94,189),(125,196),(164,193),(202,200),(233,190),(255,194),(255,223),(0,223)],fill=color('W'))
def pine(x,y,h):
    d.rectangle((x-1,y+h-3,x+1,y+h+3),fill=color('b'))
    for top,half in [(y,3),(y+h//4,5),(y+h//2,7)]:
        d.polygon([(x,top),(x-half,top+h//2),(x+half,top+h//2)],fill=color('H'))
        line(d,[(x,top),(x-half,top+h//2)],'C')
        rect(d,(x-1,top+2,x+1,top+3),'W')
for x,y,h in [(8,159,30),(26,171,22),(230,165,25),(248,154,34)]: pine(x,y,h)
for x,y,w,h in [(44,173,36,24),(100,169,46,26),(171,177,35,22)]:
    rect(d,(x,y,x+w,y+h),'D'); rect(d,(x+2,y+3,x+w-2,y+h),'b')
    d.polygon([(x-5,y+2),(x+w//2,y-13),(x+w+5,y+2)],fill=color('N'))
    line(d,[(x-5,y),(x+w//2,y-14),(x+w+5,y)],'W',3)
    rect(d,(x+w-9,y-12,x+w-5,y-4),'R'); rect(d,(x+w-10,y-13,x+w-4,y-12),'W')
    for wx in (x+6,x+w-12):
        rect(d,(wx,y+7,wx+6,y+14),'N'); rect(d,(wx+1,y+8,wx+5,y+13),'Y')
        line(d,[(wx+3,y+8),(wx+3,y+13)],'b')
    rect(d,(x+w//2-3,y+11,x+w//2+3,y+h),'N')
    line(d,[(x-3,y+h+1),(x+w+3,y+h+1)],'C')
title.alpha_composite(smalls[0],(150,190))
lettering(title,'2026',214,'N')
save('title.png',title)

def validate():
    expected={'santa_16x16.png':(80,16),'santabig_16x24.png':(80,24),
              'snowman_16x16.png':(32,16),'penguin_16x16.png':(32,16),
              'cocoa.png':(16,16),'tiles_16x16.png':(176,16),
              'cave_16x16.png':(176,16),'title.png':(256,224)}
    for name,size in expected.items():
        im=Image.open(OUT/name).convert('RGBA')
        assert im.size==size,(name,im.size)
        assert all(p[:3] in RGB and p[3] in (0,255) for p in im.getdata()),name
    assert len(set(title.crop((32,60,225,151)).getdata()))==1
    for frames,h in [(smalls,16),(bigs,24)]:
        for f in frames: assert f.getbbox()[3]==h
    for frames in (smalls,bigs):
        assert len({f.tobytes() for f in frames})==5
    print('Validated 8 PNGs: exact dimensions, palette, binary alpha, pose registration and clear menu area.')

validate()
# Contact sheet is a native-grid layout magnified exactly 4x with nearest neighbor.
# Labels are preview-only and never contaminate source sheets.
preview=Image.new('RGB',(288,540),RGB[1]); pd=ImageDraw.Draw(preview)
y=5
for name,im in ART.items():
    pd.text((8,y),name,fill=RGB[3]); y+=13
    # Transparent pixels reveal the same calm navy used by the game sky.
    preview.paste(im,(8,y),im)
    if name!='title.png':
        fw=16
        for x in range(8,8+im.width,fw):
            pd.line((x,y+im.height+1,x+fw-2,y+im.height+1),fill=RGB[2])
    y+=im.height+7
preview=preview.crop((0,0,288,y+1))
preview.resize((preview.width*4,preview.height*4),Image.Resampling.NEAREST).save(HERE/'preview.png')
print(f'Wrote contact sheet: {HERE / "preview.png"}')
