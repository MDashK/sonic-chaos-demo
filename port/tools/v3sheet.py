import sys,glob; from PIL import Image
s=sorted(glob.glob('win/out/v3k/%s/w*.png'%sys.argv[2])); c=int(sys.argv[3]); w,h=480,272
o=Image.new('RGB',(c*w,(len(s)+c-1)//c*h)); [o.paste(Image.open(f).convert('RGB').resize((w,h)),(i%c*w,i//c*h)) for i,f in enumerate(s)]; o.save(sys.argv[1]); print(len(s),Image.open(s[0]).size if s else '')
