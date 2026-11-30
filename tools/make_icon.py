# Делает resources/icon.ico (иконка exe) из любой вашей картинки:
#   pip install pillow
#   python tools/make_icon.py моя_картинка.png
# Саму картинку для окна положите как resources/logo.png (лучше квадратную, 512x512).
import sys
from PIL import Image

src = sys.argv[1] if len(sys.argv) > 1 else "resources/logo.png"
img = Image.open(src).convert("RGBA")
side = min(img.size)
img = img.crop(((img.width - side) // 2, (img.height - side) // 2,
                (img.width + side) // 2, (img.height + side) // 2)).resize((512, 512), Image.LANCZOS)
img.save("resources/logo.png")
img.save("resources/icon.ico", sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
print("Готово: resources/logo.png и resources/icon.ico")
