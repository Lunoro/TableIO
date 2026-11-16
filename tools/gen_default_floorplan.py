"""Generates resources/default-floorplan.json - the floor plan a new event starts with.

Usage:  python tools/gen_default_floorplan.py resources/default-floorplan.json

The plan is an invented example: a hall with round tables, a restaurant and a
salon. All coordinates are plan units. For a real venue nobody has to change
this file: draw the rooms in the floor plan editor of the app and save them as
a template (*.tableplan).
"""
import json
import sys

PLAN_WIDTH, PLAN_HEIGHT = 1420, 820
CHAIR = 13  # distance between the edge of a table and the centre of a chair

areas = []
tables = []


def area(kind, x, y, w, h, text=""):
    areas.append({"kind": kind, "x": x, "y": y, "w": w, "h": h, "text": text})


def table(number, shape, x, y, w, h, seats):
    """seats: {seat number: (x, y)} - centres in plan coordinates."""
    tables.append({
        "number": number, "shape": shape, "x": x, "y": y, "w": w, "h": h,
        "seats": [{"number": n, "x": sx, "y": sy} for n, (sx, sy) in sorted(seats.items())],
    })


def side_table(number, x, y, per_side):
    """Chairs on the long sides: the left ones from the bottom up, then the right ones downwards."""
    w, h, step = 40, per_side * 25 + 5, 25
    first = y + 15
    seats = {}
    for i in range(per_side):
        seats[i + 1] = (x - CHAIR, first + (per_side - 1 - i) * step)
        seats[per_side + i + 1] = (x + w + CHAIR, first + i * step)
    table(number, "rectangle", x, y, w, h, seats)


# --- Hall: six round tables, dance floor and stage ---------------------------
area("room", 40, 40, 880, 370)
area("title", 380, 372, 200, 28, "Festsaal")
area("danceFloor", 570, 90, 200, 230, "Tanzfläche")
area("service", 800, 90, 90, 230, "Bühne")
area("fixture", 60, 372, 260, 26, "Buffet")

# Eight chairs, clockwise from the upper right: 1-2 right, 3-4 below, 5-6 left, 7-8 on top.
for number, cx, cy in [(701, 130, 120), (702, 290, 120), (703, 450, 120),
                       (704, 130, 280), (705, 290, 280), (706, 450, 280)]:
    d, o, r = 47, 11, 34
    table(number, "round", cx - r, cy - r, 2 * r, 2 * r, {
        1: (cx + d, cy - o), 2: (cx + d, cy + o), 3: (cx + o, cy + d), 4: (cx - o, cy + d),
        5: (cx - d, cy + o), 6: (cx - d, cy - o), 7: (cx - o, cy - d), 8: (cx + o, cy - d)})

# --- Entrance side -----------------------------------------------------------
area("service", 960, 120, 420, 110, "Foyer")
area("fixture", 960, 240, 130, 60, "Garderobe")
area("fixture", 1105, 240, 130, 60, "WC Damen")
area("fixture", 1250, 240, 130, 60, "WC Herren")
area("terrace", 960, 310, 420, 100, "Terrasse")

# --- Restaurant --------------------------------------------------------------
area("room", 40, 440, 860, 340)
area("title", 390, 628, 180, 26, "Restaurant")
area("divider", 250, 460, 5, 150)
area("divider", 690, 460, 5, 150)
area("bar", 60, 742, 230, 14)
area("text", 145, 718, 60, 20, "Theke")
area("fixture", 600, 742, 280, 26, "Buffet")

side_table(201, 80, 465, 5)
side_table(202, 180, 465, 4)

# 203-206: 1-2 on the left, 3-4 across the top, 5-6 on the right
for number, x in [(203, 295), (204, 395), (205, 495), (206, 595)]:
    y, w, h = 500, 48, 62
    table(number, "rectangle", x, y, w, h, {
        1: (x - CHAIR, y + 46), 2: (x - CHAIR, y + 18), 3: (x + 12, y - CHAIR),
        4: (x + 36, y - CHAIR), 5: (x + w + CHAIR, y + 18), 6: (x + w + CHAIR, y + 46)})

# 207: 1-2 on the left, 3-4 on the right, 5-6 at the bottom from right to left
table(207, "rectangle", 730, 480, 48, 62, {
    1: (717, 526), 2: (717, 498), 3: (791, 498), 4: (791, 526), 5: (766, 555), 6: (742, 555)})
table(208, "rectangle", 830, 480, 36, 50, {
    1: (817, 518), 2: (817, 492), 3: (879, 492), 4: (879, 518)})
table(209, "rectangle", 828, 575, 26, 26, {1: (815, 588), 2: (867, 588)})

# 210-213: 1-2 on the right downwards, 3-4 on the left upwards
for number, x in [(210, 340), (211, 440), (212, 540), (213, 640)]:
    y, w, h = 675, 36, 50
    table(number, "rectangle", x, y, w, h, {
        1: (x + w + CHAIR, y + 12), 2: (x + w + CHAIR, y + 38),
        3: (x - CHAIR, y + 38), 4: (x - CHAIR, y + 12)})

# --- Salon: two rows of four, chairs above and below ---------------------------
area("room", 930, 440, 450, 230)
area("title", 1290, 542, 80, 26, "Salon")
area("service", 930, 690, 450, 90, "Küche")

# Upper row: 1-2 above, 3-4 below, clockwise. Lower row the other way round.
for number, x in [(301, 960), (302, 1045), (303, 1130), (304, 1215)]:
    table(number, "rectangle", x, 480, 48, 36, {
        1: (x + 12, 467), 2: (x + 36, 467), 3: (x + 36, 529), 4: (x + 12, 529)})
for number, x in [(305, 960), (306, 1045), (307, 1130), (308, 1215)]:
    table(number, "rectangle", x, 595, 48, 36, {
        1: (x + 36, 644), 2: (x + 12, 644), 3: (x + 12, 582), 4: (x + 36, 582)})

plan = {"format": "tableio-floorplan", "version": 1,
        "width": PLAN_WIDTH, "height": PLAN_HEIGHT, "areas": areas, "tables": tables}
with open(sys.argv[1], "w", encoding="utf-8", newline="\n") as f:
    json.dump(plan, f, ensure_ascii=False, indent=1)

seat_count = sum(len(t["seats"]) for t in tables)
print(f"{len(tables)} tables, {seat_count} seats, {len(areas)} areas")
