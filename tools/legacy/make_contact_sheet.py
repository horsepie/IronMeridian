from PIL import Image
import glob, os

files = sorted(glob.glob("assets/*.png"))
# exclude guy.png? include
thumbs = []
for f in files:
    im = Image.open(f).convert("RGBA")
    # scale up for visibility
    im = im.resize((im.width*2, im.height*2), Image.NEAREST)
    thumbs.append((os.path.basename(f), im))

if not thumbs:
    print("no images")
    raise SystemExit

cols = 2
rows = (len(thumbs)+cols-1)//cols
cell_w = max(t[1].width for t in thumbs)+20
cell_h = max(t[1].height for t in thumbs)+30
sheet = Image.new("RGBA", (cols*cell_w, rows*cell_h), (30,30,40,255))
from PIL import ImageDraw, ImageFont
draw = ImageDraw.Draw(sheet)
for i,(name,im) in enumerate(thumbs):
    r=i//cols; c=i%cols
    x=c*cell_w+10; y=r*cell_h+20
    sheet.paste(im, (x,y), im)
    draw.text((x, y-16), name, fill=(220,220,220,255))
out = "assets/contact_sheet.png"
sheet.save(out)
print("saved", out)
