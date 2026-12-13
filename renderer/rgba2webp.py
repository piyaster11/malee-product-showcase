import sys
from PIL import Image
W=int(sys.argv[1])
im=Image.frombytes('RGBA',(W,W),open(sys.argv[2],'rb').read())
im.save(sys.argv[3],'WEBP',quality=82,method=6,alpha_quality=90)
