#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Render settings-playlist-shortcuts.png, the Settings pane icon: three list
lines beside a music note, on a 78 x 121 gray coverage mask in the style of the
stock Settings icons, lit from the top and mirrored in a fading reflection
below. Drawing uses ImageMagick's `magick`.

    python3 assets/render.py
    python3 assets/render.py --check
"""

import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
from settings_icon import icon, main, supersampled  # noqa: E402

OUT = HERE / "settings-playlist-shortcuts.png"
ART_TOP, ART_BOTTOM = 14, 60


def shapes(k):
    """magick -draw arguments for the list lines and the note, white on black."""
    def rect(x0, y0, x1, y1):
        return f"roundrectangle {x0 * k},{y0 * k} {x1 * k},{y1 * k} {2 * k},{2 * k}"

    def disc(cx, cy, r):
        return f"ellipse {cx * k},{cy * k} {r * 1.25 * k},{r * k} 0,360"

    def poly(*points):
        return "polygon " + " ".join(f"{x * k},{y * k}" for x, y in points)

    return [
        "-fill", "white",
        "-draw", rect(6, 16, 42, 22),
        "-draw", rect(6, 30, 42, 36),
        "-draw", rect(6, 44, 30, 50),
        # The note: a head, a stem and a flag.
        "-draw", disc(53, 53, 7),
        "-draw", rect(57, 14, 62, 53),
        "-draw", poly((59, 14), (73, 22), (73, 30), (59, 23)),
    ]


def render(out, work):
    icon(out, work, supersampled(work, shapes), ART_TOP, ART_BOTTOM)


if __name__ == "__main__":
    main(__doc__, {OUT: render})
