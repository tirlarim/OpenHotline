#!/usr/bin/env python3
"""Draw the pictures of the controls of the touch screen.

The original game has no touch screen, so these are the only sprites that do not come from it. This script is their
source: change a size or an icon here, run it, and commit the PNG files. It needs Pillow: python3 -m pip install Pillow

    scripts/draw_touch_controls.py

A ring is one pixel wide. A disc is the checkered inside of a ring, which the game colors and lets the room show
through. Every frame of a sprite has the same size, so the smaller rings stand in the middle of the largest one.
"""

import math
from pathlib import Path

from PIL import Image

SPRITES = Path(__file__).resolve().parent.parent / "resources" / "sprites"
WHITE = (255, 255, 255, 255)
# The frames of sprTouchRing and sprTouchDisc: a button with a stick, a small button, the pause and the knob of a stick.
RADII = (24, 16, 10, 9)
# The frames of sprTouchIcon, in this order.
ICONS = {
    "take": [
        "....#.#....",
        "..#.#.#.#..",
        "..#.#.#.#..",
        "..#.#.#.#..",
        "..#.#.#.#..",
        "#.#######..",
        "#.#######..",
        "#########..",
        "#########..",
        ".########..",
        "..######...",
        "..######...",
    ],
    "throw": [
        ".........##......",
        ".........###.....",
        "######....###....",
        "...........###...",
        "...........####..",
        ".#######....####.",
        ".............####",
        "..............###",
        "#####..........#.",
    ],
    "finish": [
        ".#######.",
        "#########",
        "##..#..##",
        "##..#..##",
        "#########",
        ".###.###.",
        ".#######.",
        "..#.#.#..",
        "..#.#.#..",
    ],
    "pause": [
        "###..###",
        "###..###",
        "###..###",
        "###..###",
        "###..###",
        "###..###",
        "###..###",
        "###..###",
    ],
    "fist": [
        "..##.##.##...",
        ".###.##.###..",
        ".###.##.####.",
        ".###########.",
        ".############",
        ".####....####",
        ".###.########",
        ".###########.",
        "..#########..",
        "...#######...",
    ],
    "back": [
        "....#",
        "...##",
        "..##.",
        ".##..",
        "##...",
        ".##..",
        "..##.",
        "...##",
        "....#",
    ],
    # The attack button shows these where it does not hit: put something away, answer a telephone, speak to somebody,
    # open a door or a window, and use a machine.
    "put": [
        "....###....",
        "....###....",
        "....###....",
        "..#######..",
        "...#####...",
        "....###....",
        ".....#.....",
        "...........",
        "##.......##",
        "##.......##",
        "###########",
        "###########",
    ],
    "phone": [
        ".###.......",
        "#####......",
        "#####......",
        ".####......",
        "..##.......",
        "..##.......",
        "...##......",
        "....##.##..",
        ".....#####.",
        "......#####",
        ".......###.",
    ],
    "talk": [
        ".#########.",
        "###########",
        "##.......##",
        "##.#.#.#.##",
        "##.......##",
        "###########",
        ".#########.",
        "..###......",
        "..##.......",
        "..#........",
    ],
    "open": [
        "###########",
        "#.....#####",
        "#.....#####",
        "#.....#####",
        "#.....#####",
        "#.....##.##",
        "#.....#####",
        "#.....#####",
        "#.....#####",
        "#.....#####",
        "###########",
    ],
    "use": [
        "..##.......",
        "..##.......",
        "..##.......",
        "..##.##....",
        "..########.",
        "#.#########",
        "###########",
        ".##########",
        "..########.",
        "...######..",
    ],
}
ICON_SIZE = 17


def circle(radius, inside):
    size = 2 * RADII[0]
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    for y in range(size):
        for x in range(size):
            distance = math.hypot(x + 0.5 - size / 2, y + 0.5 - size / 2)
            if inside(distance, x, y):
                image.putpixel((x, y), WHITE)
    return image


def icon(rows):
    image = Image.new("RGBA", (ICON_SIZE, ICON_SIZE), (0, 0, 0, 0))
    left = (ICON_SIZE - max(len(row) for row in rows)) // 2
    top = (ICON_SIZE - len(rows)) // 2
    for y, row in enumerate(rows):
        for x, pixel in enumerate(row):
            if pixel == "#":
                image.putpixel((left + x, top + y), WHITE)
    return image


def main():
    for frame, radius in enumerate(RADII):
        circle(radius, lambda distance, x, y: radius - 1 <= distance < radius).save(SPRITES / f"sprTouchRing_{frame}.png")
        circle(radius, lambda distance, x, y: distance < radius - 1 and (x + y) % 2 == 0).save(SPRITES / f"sprTouchDisc_{frame}.png")
    for frame, rows in enumerate(ICONS.values()):
        icon(rows).save(SPRITES / f"sprTouchIcon_{frame}.png")


if __name__ == "__main__":
    main()
