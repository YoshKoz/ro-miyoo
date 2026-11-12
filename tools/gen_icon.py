# /// script
# requires-python = ">=3.11"
# dependencies = ["pillow>=11"]
# ///
"""Draw the 80x80 Onion app icon procedurally (no Gravity art).

  uv run tools/gen_icon.py <out.png> [label]
"""
import sys

from PIL import Image, ImageDraw


def main() -> None:
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    label = sys.argv[2] if len(sys.argv) > 2 else "RO"
    im = Image.new("RGBA", (80, 80), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((2, 2, 77, 77), 14, fill=(46, 92, 54, 255), outline=(20, 40, 24, 255), width=2)
    d.ellipse((16, 22, 64, 64), fill=(240, 140, 170, 255), outline=(150, 60, 90, 255), width=2)
    d.ellipse((30, 36, 35, 43), fill=(30, 20, 20, 255))
    d.ellipse((45, 36, 50, 43), fill=(30, 20, 20, 255))
    d.arc((32, 42, 48, 54), 20, 160, fill=(120, 30, 50, 255), width=2)
    d.ellipse((24, 28, 32, 34), fill=(255, 220, 230, 255))
    d.text((6, 4), label, fill=(255, 255, 255, 255))
    im.save(sys.argv[1])


if __name__ == "__main__":
    main()
