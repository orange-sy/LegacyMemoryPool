"""Build the original launcher tile, or compare the shipped PNG with its source."""
import argparse
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
TARGET = ROOT / "device/pool/main.png"


def artwork():
    image = Image.new("RGBA", (64, 64))
    d = ImageDraw.Draw(image)
    d.rounded_rectangle((0, 0, 63, 63), radius=11, fill="#061422")
    d.rounded_rectangle((2, 2, 61, 61), radius=9, outline="#163348")
    # Bifurcated caudal fin, dorsal sail and two individually tapered ventral fins.
    d.polygon([(6,20),(12,22),(23,29),(24,36),(12,43),(6,46),(9,34)],fill="#1884b8")
    d.polygon([(6,20),(12,22),(21,29),(16,28),(8,24)], fill="#6beedc")
    d.polygon([(8,42),(20,35),(14,41),(6,46)],fill="#59c7ef")
    d.polygon([(22,27),(25,20),(33,12),(37,11),(34,21),(40,22)],fill="#399cdd")
    d.line([(24,22),(32,14),(36,12)],fill="#a0f7ee",width=2)
    d.polygon([(26,39),(35,39),(29,47),(23,51)],fill="#2379bb")
    d.line([(24,49),(29,44)],fill="#6fe5ee",width=2)
    d.polygon([(15,33),(21,27),(30,22),(37,20),(44,20),(51,23),(55,27),
               (58,30),(55,32),(57,33),(50,37),(42,40),(32,42),(24,40),(20,36)],fill="#4acfd4")
    d.polygon([(17,33),(28,31),(37,29),(48,27),(54,29),(52,33),(47,36),
               (38,39),(29,40),(23,38)],fill="#247fb5")
    d.polygon([(21,29),(31,23),(39,21),(45,21),(50,23),(47,24),(38,24),
               (30,26),(23,31)],fill="#a4fff0")
    d.line([(23,35),(31,33),(39,29)],fill="#78fdf0",width=2)
    d.polygon([(36,33),(42,31),(39,36),(33,39)],fill="#48b1e0")
    d.line([(43,25),(41,28),(42,33)],fill="#126884",width=1)
    d.rectangle((48,25,52,29),fill="#071c32")
    d.rectangle((48,25,50,27),fill="#fff1ac")
    d.point((54,32),fill="#b0fff0")
    for x,y,r in [(53,16,2),(57,10,1)]:
        d.ellipse((x-r,y-r,x+r,y+r),outline="#61c4dd")
    return image.resize((128,128),Image.Resampling.NEAREST)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    icon = artwork()
    if args.check:
        with Image.open(TARGET) as actual:
            assert actual.format == "PNG" and actual.mode == "RGBA" and actual.size == icon.size
            assert actual.tobytes() == icon.tobytes()
        assert "icon = main.png" in (TARGET.parent / "app.info").read_text(encoding="utf-8").splitlines()
    else:
        icon.save(TARGET, "PNG", optimize=True)


if __name__ == "__main__":
    main()
