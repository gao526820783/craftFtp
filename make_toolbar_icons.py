# 生成 16x16 彩色工具栏图标（与Xftp风格一致），输出为单个 BMP 供 .rc 嵌入
from PIL import Image, ImageDraw

def make_icon(draw_fn):
    img = Image.new("RGBA",(16,16),(0,0,0,0))
    d = ImageDraw.Draw(img)
    draw_fn(d)
    return img

# 上传：绿色向上箭头
def up(d):
    d.polygon([(8,1),(13,7),(9,7),(9,14),(7,14),(7,7),(3,7)], fill=(34,139,34,255))
# 下载：蓝色向下箭头
def down(d):
    d.polygon([(8,15),(13,9),(9,9),(9,2),(7,2),(7,9),(3,9)], fill=(30,90,200,255))
# 断开：红色断开的连接
def disc(d):
    d.line([(3,13),(7,9)],fill=(200,30,30,255),width=2)
    d.line([(9,7),(13,3)],fill=(200,30,30,255),width=2)
    d.rectangle([2,2,6,6],outline=(150,20,20,255),width=2)
    d.rectangle([10,10,14,14],outline=(150,20,20,255),width=2)
# 刷新：蓝色环形箭头
def refresh(d):
    d.ellipse([2,2,14,14],outline=(40,90,190,255),width=2)
    d.polygon([(12,1),(15,4),(11,5)],fill=(40,90,190,255))

icons=[up,down,disc,refresh]
strip=Image.new("RGBA",(16*len(icons),16),(0,0,0,0))
for i,fn in enumerate(icons):
    strip.paste(make_icon(fn),(i*16,0))
# 保存为 24-bit BMP（toolbar image list 用），并去掉alpha合成到白底
bg=Image.new("RGB",strip.size,(255,255,255))
bg.paste(strip,mask=strip.split()[3])
bg.save("toolbar.bmp")
print("toolbar.bmp saved", bg.size)
