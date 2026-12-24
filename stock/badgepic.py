import sys
from pathlib import Path
from PIL import Image, ImageOps

SIDE = 368

def convert(src, dst_dir):
    img = ImageOps.exif_transpose(Image.open(src)).convert("RGB")
    img = ImageOps.fit(img, (SIDE, SIDE), Image.LANCZOS)
    out = Path(dst_dir) / (Path(src).stem[:8] + ".jpg")
    img.save(out, "JPEG", quality=90, subsampling=0, progressive=False, optimize=False)
    return out

if __name__ == "__main__":
    *files, dst = sys.argv[1:]
    for f in files:
        print(convert(f, dst))
