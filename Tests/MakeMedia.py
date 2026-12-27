from PIL import Image,ImageDraw
from psd_tools import PSDImage
from psd_tools.api.layers import PixelLayer,Group
from psd_tools.constants import Compression
from pathlib import Path
import os
Path('formats').mkdir(exist_ok=True)
os.chdir('formats')
a=Image.new('RGB',(420,300),(233,142,45)); d=ImageDraw.Draw(a)
d.rectangle((0,0,120,150),fill=(35,88,199))
d.ellipse((175,110,245,190),fill=(6,119,85))
b=Image.new('RGB',(260,390),(20,163,117));d=ImageDraw.Draw(b)
d.rectangle((50,80,200,280),fill=(255,240,196))
for ext in ('png','jpg','webp','gif','bmp','tiff','avif'):
 try:a.save('Test.'+ext)
 except Exception as e:print('skip',ext,e)
a.save('Pages.pdf',save_all=True,append_images=[b])
a.copy().save('Pages.tif',save_all=True,append_images=[b.copy()],compression='raw')
a.save('Moving.gif',save_all=True,append_images=[Image.new('RGB',a.size,(0,0,0))],duration=500,loop=0)
for codec in list(Compression):
 psd=PSDImage.new('RGB',(420,300),color=(10,10,10))
 s=PixelLayer.frompil(Image.new('RGB',(420,300),(40,65,132)),psd,'Base',compression=codec)
 group=Group.new(psd,name='Art')
 t=PixelLayer.frompil(Image.new('RGBA',(210,150),(255,40,16,255)),group,'Red',left=120,top=80,compression=codec)
 u=PixelLayer.frompil(Image.new('RGBA',(100,60),(8,175,93,255)),group,'Green',left=160,top=120,compression=codec)
 v=PixelLayer.frompil(Image.new('RGB',(90,120),(255,170,0)),psd,'Hidden',compression=codec)
 v.visible=False

 psd.save('Test-%d.psd'%codec.value)

import subprocess,shutil
subprocess.run(['/usr/bin/sips','-s','format','heic','Test.png','--out','Test.heic'],check=True)
shutil.copyfile('Test.heic','Test.heif')
