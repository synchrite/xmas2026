"""Build Dandy TV clips/adventures, or the small original demonstration disk.

TV: content_disk.py tv source.gif OUTPUT.DTV --title "..." --fps 8
Game: content_disk.py game story.json OUTPUT.DGA
Demo: content_disk.py demo build/content-demo
Raw ProTracker .MOD files may be copied to a content disk without conversion.
Only Pillow is required; none of this authoring tool runs under DOS.
"""
import argparse
import json
import math
from pathlib import Path
import struct
import textwrap
from PIL import Image, ImageDraw, ImageSequence

def text(value, length):
    raw=value.encode('ascii')
    if len(raw)>=length:
        raise ValueError(f'text exceeds {length-1} characters: {value!r}')
    return raw+bytes(length-len(raw))

def tv(frames, title, fps=8, size=(96,72)):
    frames=[im.convert('RGB').resize(size,Image.Resampling.LANCZOS) for im in frames]
    if not frames or len(frames)>256 or not 1<=fps<=20:
        raise ValueError('TV needs 1..256 frames, 1..20 fps')
    w,h=size
    if not 8<=w<=160 or not 8<=h<=120 or w*h%2:
        raise ValueError('TV dimensions: 8..160 by 8..120, even pixel count')
    atlas=Image.new('RGB',(w,h*len(frames)))
    for i,im in enumerate(frames):atlas.paste(im,(0,i*h))
    quant=atlas.quantize(colors=16,method=Image.Quantize.MEDIANCUT)
    palette=quant.getpalette()[:48]
    raw=bytes(quant.get_flattened_data())
    packed=bytes((a<<4)|b for a,b in zip(raw[::2],raw[1::2]))
    return b'DTV1'+struct.pack('<4H',w,h,len(frames),fps)+text(title,32)+bytes(palette)+packed

def game(data):
    nodes=data['nodes']
    if not 1<=len(nodes)<=64:raise ValueError('game needs 1..64 nodes')
    result=b'DGA1'+text(data['title'],32)+struct.pack('<H',len(nodes))
    for node in nodes:
        wrapped='\n'.join(textwrap.fill(line,57) for line in node['text'].splitlines())
        if not wrapped:raise ValueError('nodes need text')
        result+=text(wrapped,240)
        choices=node.get('choices',[])
        if len(choices)>2:raise ValueError('at most two choices per node')
        for i in range(2):
            if i<len(choices):
                label,target=choices[i]
                if not label or not 0<=target<len(nodes):raise ValueError('invalid choice')
                result+=text(label,48)+struct.pack('<H',target)
            else:result+=bytes(48)+b'\xff\xff'
    return result

def demo(folder):
    folder.mkdir(parents=True,exist_ok=True)
    frames=[]
    for i in range(16):
        im=Image.new('RGB',(96,72),(4,12,30));d=ImageDraw.Draw(im)
        d.rectangle((0,54,95,71),fill=(18,57,42))
        d.polygon([(69,10),(51,54),(87,54)],fill=(26,111,58))
        for j in range(8):
            x=60+j%3*8;y=24+j//3*10
            d.point((x,y),fill=(255,200,50) if (i+j)%4 else (220,48,40))
        d.text((2,4),'DISK TV',fill=(255,235,150));d.text((2,61),'RAM ONLY',fill=(220,230,255))
        d.ellipse((i*5%80,41,i*5%80+8,49),fill=(236,235,215));frames.append(im)
    (folder/'DISKTV.DTV').write_bytes(tv(frames,'A Christmas disk broadcast'))
    data={'title':'The Missing Christmas Disk','nodes':[
        {'text':'The cat has hidden the Christmas disk. You hear a faint purr by the sofa. Where will you look?',
         'choices':[['Look under the sofa',1],['Ask the cat politely',2]]},
        {'text':'You find a sock and a very surprised dust bunny. The disk is not here.',
         'choices':[['Ask the cat',2],['Look behind the tree',3]]},
        {'text':'The cat opens one eye. A treat might help her remember.',
         'choices':[['Offer a kitty treat',4],['Ask about the tree',3]]},
        {'text':'Behind the tree you find a label: PROPERTY OF THE CAT. The mystery deepens.',
         'choices':[['Offer the cat a treat',4],['Search the sofa again',1]]},
        {'text':'Crunch! The cat nudges the disk from under her paw. You found it. Merry Christmas!',
         'choices':[]}]}
    (folder/'CATDISK.DGA').write_bytes(game(data))
    (folder/'CATDISK.JSON').write_text(json.dumps(data,indent=2)+'\n')
    mod=bytearray(1084+1024+32)
    mod[:20]=b'Dandy Disk Chime'.ljust(20,b'\0')
    mod[20:42]=b'Original sine chime'.ljust(22,b'\0')
    mod[42:44]=b'\0\x10';mod[45]=40;mod[48:50]=b'\0\x10'
    mod[950]=1;mod[1080:1084]=b'M.K.'
    for row,period in [(0,428),(4,339),(8,285),(12,214),(16,285)]:
        pos=1084+row*16;mod[pos]=period>>8;mod[pos+1]=period&255;mod[pos+2]=16
    mod[1084+20*16+2]=11  # B00: short original loop
    mod[-32:]=bytes(round(100*math.sin(i*math.tau/32))&255 for i in range(32))
    (folder/'CHIME.MOD').write_bytes(mod)
    (folder/'README.TXT').write_text('DANDY CONTENT DEMO\nOpen the Dandy PC, press I, then scan this disk.\nIncludes an original TV loop and a small original adventure.\nLoaded copies are RAM only; they disappear on exit/reboot.\n')
    print('Created original TV and adventure examples:',folder)

if __name__=='__main__':
    ap=argparse.ArgumentParser();sub=ap.add_subparsers(dest='command',required=True)
    p=sub.add_parser('tv');p.add_argument('source',type=Path);p.add_argument('output',type=Path);p.add_argument('--title',required=True);p.add_argument('--fps',type=int,default=8)
    p=sub.add_parser('game');p.add_argument('source',type=Path);p.add_argument('output',type=Path)
    p=sub.add_parser('demo');p.add_argument('folder',type=Path)
    args=ap.parse_args()
    if args.command=='tv':args.output.write_bytes(tv(ImageSequence.Iterator(Image.open(args.source)),args.title,args.fps))
    elif args.command=='game':args.output.write_bytes(game(json.loads(args.source.read_text())))
    else:demo(args.folder)
