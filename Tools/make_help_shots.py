"""Make the how-to-play pictures from real frames of the game.

1. The game stages four moments of a run and saves full 1280x720 frames:
       Build/Windows/Game.exe --help-shots=<app>/Saved/HelpShotsRaw
   (pass --capture to this script to run that step for you; it exits by itself).
   The folder is always passed as an absolute path, so the frames land in this app's
   Saved/HelpShotsRaw whatever folder the game starts in, and the game captures from a
   fixed, fully unlocked profile held in memory (it neither reads nor writes the real save).
2. This script crops each frame to the part the guide page talks about and writes
   Content/HelpShots/<name>_1x.png (sized for a 1280x720 screen) and _2x.png
   (the crop at full captured resolution, used on larger screens).

Run from the app folder:  python -X utf8 Tools/make_help_shots.py [--capture]
"""
import os
import subprocess
import sys
import time

from PIL import Image

APP = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(APP, "Saved", "HelpShotsRaw")
OUT = os.path.join(APP, "Content", "HelpShots")

# picture area of a guide page at 1280x720 is 524x354
AREA_W, AREA_H = 524, 354

# name: (raw frame, crop box left, top, right, bottom)
CROPS = {
    "page1": (1, (0, 0, 1280, 720)),      # the whole screen during a run
    "page2": (2, (0, 0, 700, 473)),       # glow counter, recharging cards, held card, motes
    "page3": (3, (160, 0, 800, 432)),     # fusion banner, held card over a defender, fuse hint
    "page4": (4, (150, 120, 870, 606)),   # pylon running down lane 3 into the Murk
}
# key strip along the bottom of the screen: the left keys and the right toggles, side by side
KEY_ROW = (688, 718)
KEY_PARTS = [(0, 672), (842, 1272)]
KEYS_1X_W = 944


def fit(w, h, max_w, max_h):
    k = min(max_w / w, max_h / h)
    return max(1, round(w * k)), max(1, round(h * k))


def save(img, name):
    path = os.path.join(OUT, name + ".png")
    img.save(path, optimize=True)
    print(f"{name}.png  {img.width}x{img.height}")


def main():
    if "--capture" in sys.argv:
        exe = os.path.join(APP, "Build", "Windows", "Game.exe")
        started = time.time()
        game = subprocess.Popen([exe, f"--help-shots={RAW}", "-stdout"], cwd=APP)
        try:
            code = game.wait(timeout=600)
        except subprocess.TimeoutExpired:
            # Game.exe is a launcher: the real game runs as its child, so end the whole tree
            subprocess.run(["taskkill", "/T", "/F", "/PID", str(game.pid)], capture_output=True)
            sys.exit("help-shots: the game did not finish within 10 minutes and was stopped")
        if code != 0:
            sys.exit(f"help-shots: the game exited with code {code}")
        stale = [i for i in range(1, 5)
                 if not os.path.exists(os.path.join(RAW, f"raw{i}.png"))
                 or os.path.getmtime(os.path.join(RAW, f"raw{i}.png")) < started - 1]
        if stale:
            sys.exit(f"the game did not write fresh frames {stale} to {RAW}")
    os.makedirs(OUT, exist_ok=True)
    frames = {}
    for i in range(1, 5):
        p = os.path.join(RAW, f"raw{i}.png")
        if not os.path.exists(p):
            sys.exit(f"missing {p} - run the game with --help-shots first (or pass --capture)")
        frames[i] = Image.open(p).convert("RGB")

    for name, (idx, box) in CROPS.items():
        crop = frames[idx].crop(box)
        save(crop.resize(fit(crop.width, crop.height, AREA_W, AREA_H), Image.LANCZOS), name + "_1x")
        save(crop, name + "_2x")

    src = frames[1]
    parts = [src.crop((a, KEY_ROW[0], b, KEY_ROW[1])) for a, b in KEY_PARTS]
    # the two parts join directly; each already ends in a stretch of the strip's own background
    strip = Image.new("RGB", (sum(p.width for p in parts), KEY_ROW[1] - KEY_ROW[0]))
    x = 0
    for p in parts:
        strip.paste(p, (x, 0))
        x += p.width
    save(strip.resize((KEYS_1X_W, round(strip.height * KEYS_1X_W / strip.width)), Image.LANCZOS), "keys_1x")
    save(strip, "keys_2x")


if __name__ == "__main__":
    main()
