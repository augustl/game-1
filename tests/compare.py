"""Compare the same scenes from the current Metal and Vulkan builds."""

from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageStat

root = Path("visual")
scenes = ("oil", "covers", "open", "rack", "refill", "oil-ok",
          "wash", "deck-left", "deck-right", "foam", "rinse", "drain", "lift", "roof", "serviced",
          "transfer", "arrival", "station", "station-cab", "cockpit", "chase", "crater", "floor",
          "dust", "dust-cab", "weather", "taxi-cab", "taxi-lane", "lane", "rear", "contact", "reverse", "hold", "hold-open", "coupling", "landing",
          "swivel", "chair", "walking-flight", "harness", "aft-console", "aft-release", "aft-hold", "dock-cam", "no-signal", "warehouse",
          "aft-miss", "aft-brake", "aft-link", "coupling-offset", "aft-connected", "stair-connected",
          "pallet-locked", "pallet-free", "stair-entry", "stair-panel", "pilot", "empty-lift", "aisle", "scanner")
drivers = ("metal", "vulkan")
sheet = Image.new("RGB", (1280, 24 + 360 * len(scenes)))
draw = ImageDraw.Draw(sheet)
for col, driver in enumerate(drivers):
    draw.text((640 * col + 8, 4), driver, fill="white")

failed = False
for row, scene in enumerate(scenes):
    frames = []
    for col, driver in enumerate(drivers):
        path = root / driver / f"{scene}.png"
        frame = Image.open(path).convert("RGB")
        if frame.size != (1280, 720):
            raise SystemExit(f"{path}: unexpected size {frame.size}")
        sheet.paste(frame.reduce(2), (640 * col, 24 + 360 * row))
        # Average 8 x 8 blocks so small differences in edges and noise matter less.
        reduced = frame.reduce(8)
        if max(ImageStat.Stat(reduced).stddev) < 10:
            print(f"{path}: image lacks contrast")
            failed = True
        # The lower left of the white staff badge used to show the
        # operator's glove on both drivers, so a comparison missed it.
        if scene == "scanner":
            badge = frame.crop((545, 381, 588, 423)).convert("L")
            if ImageStat.Stat(badge).mean[0] < 80:
                print(f"{path}: the scanner cannot see the whole badge")
                failed = True
        frames.append(reduced)

    diff = ImageChops.difference(*frames)
    error = max(ImageStat.Stat(diff).mean)
    print(f"{scene}: largest mean channel difference {error:.2f}/255")
    if error > 5:
        print(f"{scene}: difference exceeds 5/255")
        failed = True

sheet.save(root / "comparison.png")
print("Compare Metal (left) and Vulkan (right) in build/visual/comparison.png")
raise SystemExit(int(failed))
