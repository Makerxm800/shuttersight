#!/usr/bin/env python3
"""Shutter Sans — an original typeface drawn from scratch for ShutterSight.

Every glyph is defined here as an original skeleton (lines, arcs and
Beziers on a 1000-unit grid) and expanded to outlines with round
terminals, echoing the aperture blades of the ShutterSight logo.
Nothing is traced or copied from any existing font.

Design: geometric-humanist sans, tall x-height for small UI text,
double-storey a, single-storey g with a hooked tail, curved R leg,
slashed Q tail, open apertures (c/e/s terminals cut on a diagonal
by ending their arcs early), tabular figures.

Requires: fonttools, shapely.  Usage: make_shutter_sans.py [outdir]
"""
import math
import os
import sys

from shapely.geometry import LineString, Polygon
from shapely.ops import unary_union
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

CAP, BASE, XH, ASC, DESC = 655, 45, 475, 695, -175  # skeleton extremes


def arc(cx, cy, rx, ry, a0, a1, n=48):
    """Ellipse arc points, angles in degrees, a0 -> a1 (either direction)."""
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n)))
            for i in range(n + 1)]


def bez(p0, p1, p2, p3, n=36):
    pts = []
    for i in range(n + 1):
        t = i / n
        u = 1 - t
        pts.append((u**3 * p0[0] + 3 * u * u * t * p1[0] +
                    3 * u * t * t * p2[0] + t**3 * p3[0],
                    u**3 * p0[1] + 3 * u * u * t * p1[1] +
                    3 * u * t * t * p2[1] + t**3 * p3[1]))
    return pts


def cat(*parts):
    out = []
    for p in parts:
        out.extend(p[1:] if out and len(p) > 1 else p)
    return out


def ell(cx, cy, rx, ry):
    return arc(cx, cy, rx, ry, 0, 360, 72)


def arch(x0, x1, top=XH, shoulder=300):
    cx = (x0 + x1) / 2
    return cat(bez((x0, shoulder), (x0 + 4, top - 28), (cx - 78, top + 16), (cx, top + 2)),
               bez((cx, top + 2), (cx + 82, top + 14), (x1 - 4, top - 42), (x1, shoulder)),
               [(x1, BASE)])


def dot(cx, cy, r):
    return ("fill", [(cx + r * math.cos(t), cy + r * math.sin(t))
                     for t in [i * math.pi / 20 for i in range(40)]])


def rect(x0, y0, x1, y1):
    return ("fill", [(x0, y0), (x1, y0), (x1, y1), (x0, y1)])


# glyph: char -> (advance, [stroke point-lists and/or ("fill", polygon)])
G = {}


def g(ch, adv, *shapes):
    G[ch] = (adv, list(shapes))


# ---- capitals -------------------------------------------------------
g('A', 640, [(70, BASE), (320, CAP), (570, BASE)], [(168, 240), (472, 240)])
g('B', 640, [(95, BASE), (95, CAP)],
  cat([(95, CAP), (320, CAP)], arc(320, 502, 205, 153, 90, -90), [(95, 350)]),
  cat([(95, 350), (345, 350)], arc(345, 197, 225, 152, 90, -90), [(95, BASE)]))
g('C', 680, arc(345, 350, 252, 305, 52, 308, 64))
g('D', 650, [(95, BASE), (95, CAP)],
  cat([(95, CAP), (295, CAP)], arc(295, 350, 262, 305, 90, -90), [(95, BASE)]))
g('E', 610, [(95, BASE), (95, CAP)], [(95, CAP), (535, CAP)],
  [(95, 355), (465, 355)], [(95, BASE), (545, BASE)])
g('F', 560, [(95, BASE), (95, CAP)], [(95, CAP), (535, CAP)],
  [(95, 355), (455, 355)])
g('G', 700, arc(350, 350, 255, 305, 52, 330, 64),
  [(375, 320), (600, 320)], [(600, 320), (600, 150)])
g('H', 640, [(95, BASE), (95, CAP)], [(545, BASE), (545, CAP)],
  [(95, 350), (545, 350)])
g('I', 380, [(190, BASE), (190, CAP)], [(95, CAP), (285, CAP)],
  [(95, BASE), (285, BASE)])
g('J', 560, [(330, CAP), (560, CAP)],
  cat([(445, CAP), (445, 215)], arc(285, 215, 160, 170, 0, -185, 40)))
g('K', 620, [(95, BASE), (95, CAP)], [(515, CAP), (140, 330)],
  [(235, 420), (535, BASE)])
g('L', 570, [(95, CAP), (95, BASE), (520, BASE)])
g('M', 660, [(85, BASE), (85, CAP), (330, 295), (575, CAP), (575, BASE)])
g('N', 640, [(95, BASE), (95, CAP), (545, BASE), (545, CAP)])
g('O', 690, ell(345, 350, 255, 305))
g('P', 620, [(95, BASE), (95, CAP)],
  cat([(95, CAP), (330, CAP)], arc(330, 497, 212, 158, 90, -90), [(95, 340)]))
g('Q', 700, ell(340, 350, 255, 305), [(415, 130), (610, -55)])
g('R', 640, [(95, BASE), (95, CAP)],
  cat([(95, CAP), (330, CAP)], arc(330, 497, 212, 158, 90, -90), [(95, 340)]),
  bez((320, 340), (430, 300), (500, 170), (565, BASE)))
g('S', 600, cat(bez((495, 555), (440, 650), (225, 675), (165, 560)),
                bez((165, 560), (115, 465), (215, 405), (325, 362)),
                bez((325, 362), (445, 320), (535, 280), (518, 178)),
                bez((518, 178), (500, 68), (320, 22), (155, 95))))
g('T', 620, [(65, CAP), (555, CAP)], [(310, CAP), (310, BASE)])
g('U', 650, cat([(95, CAP), (95, 265)], arc(325, 265, 230, 220, 180, 360, 48),
                [(555, CAP)]))
g('V', 630, [(65, CAP), (315, BASE), (565, CAP)])
g('W', 680, [(45, CAP), (175, BASE), (315, 495), (455, BASE), (595, CAP)])
g('X', 600, [(80, CAP), (520, BASE)], [(520, CAP), (80, BASE)])
g('Y', 620, [(65, CAP), (310, 365), (555, CAP)], [(310, 365), (310, BASE)])
g('Z', 610, [(90, CAP), (520, CAP), (90, BASE), (530, BASE)])

# ---- lowercase ------------------------------------------------------
g('a', 540, ell(258, 260, 178, 215), [(436, XH), (436, BASE)])
g('b', 560, [(95, ASC), (95, BASE)], ell(305, 260, 192, 215))
g('c', 500, arc(272, 260, 188, 215, 50, 310, 56))
g('d', 560, ell(258, 260, 192, 215), [(450, ASC), (450, BASE)])
g('e', 520, [(88, 292), (452, 292)],
  arc(270, 260, 188, 215, 8, 322, 60))
g('f', 400, cat(bez((352, 688), (238, 700), (205, 612), (205, 505)),
                [(205, BASE)]), [(92, 408), (338, 408)])
g('g', 560, ell(268, 260, 190, 215),
  cat([(458, XH), (458, -48)],
      bez((458, -48), (452, -152), (345, -198), (238, -182)),
      bez((238, -182), (168, -172), (132, -128), (142, -78))))
g('h', 540, [(95, ASC), (95, BASE)], arch(95, 441))
g('i', 330, [(165, XH), (165, BASE)])
g('j', 380, cat([(285, XH), (285, -60)],
                bez((285, -60), (285, -165), (185, -195), (105, -150))))
g('k', 520, [(95, ASC), (95, BASE)], [(435, XH), (145, 245)],
  [(235, 335), (455, BASE)])
g('l', 330, cat([(165, ASC), (165, 110)],
                bez((165, 110), (165, 55), (210, BASE), (265, BASE))))
g('m', 850, [(85, XH), (85, BASE)], arch(85, 415), arch(415, 745))
g('n', 540, [(95, XH), (95, BASE)], arch(95, 441))
g('o', 540, ell(270, 260, 192, 215))
g('p', 560, [(95, XH), (95, DESC)], ell(305, 260, 192, 215))
g('q', 560, ell(258, 260, 192, 215),
  cat([(450, XH), (450, -120)],
      bez((450, -120), (450, -175), (500, -185), (540, -160))))
g('r', 470, [(95, XH), (95, BASE)],
  cat(bez((95, 285), (105, 420), (205, 492), (315, 478)),
      bez((315, 478), (405, 466), (448, 402), (440, 322))))
g('s', 480, cat(bez((398, 398), (355, 475), (185, 492), (138, 402)),
                bez((138, 402), (98, 325), (180, 282), (268, 255)),
                bez((268, 255), (362, 226), (425, 198), (410, 128)),
                bez((410, 128), (395, 48), (255, 22), (125, 78))))
g('t', 420, cat([(225, 625), (225, 135)],
                bez((225, 135), (225, 62), (275, BASE), (340, BASE))),
  [(88, 408), (362, 408)])
g('u', 540, cat([(95, XH), (95, 262)], arc(268, 262, 173, 217, 180, 360, 44),
                [(441, XH)]), [(441, XH), (441, BASE)])
g('v', 510, [(62, XH), (255, BASE), (448, XH)])
g('w', 660, [(45, XH), (152, BASE), (262, 398), (372, BASE), (478, XH)])
g('x', 480, [(72, XH), (408, BASE)], [(408, XH), (72, BASE)])
g('y', 510, [(62, XH), (255, 215), (448, XH)],
  cat([(255, 215), (255, -70)],
      bez((255, -70), (255, -160), (175, -192), (95, -158))))
g('z', 480, [(88, XH), (392, XH), (88, BASE), (402, BASE)])

# ---- figures (tabular, 600) -----------------------------------------
g('0', 600, ell(300, 350, 208, 305))
g('1', 600, [(178, 535), (325, CAP), (325, BASE)], [(178, BASE), (462, BASE)])
g('2', 600, cat(bez((128, 512), (150, 640), (300, 678), (395, 612)),
                bez((395, 612), (492, 545), (470, 420), (380, 320)),
                bez((380, 320), (300, 232), (185, 140), (122, BASE)),
                [(512, BASE)]))
g('3', 600, cat(bez((138, 585), (230, 668), (420, 662), (462, 545)),
                bez((462, 545), (492, 462), (420, 392), (318, 378))),
  cat(bez((318, 378), (440, 368), (505, 292), (478, 175)),
      bez((478, 175), (448, 52), (225, 22), (128, 118))))
g('4', 600, [(385, CAP), (112, 215)], [(72, 215), (528, 215)],
  [(385, CAP), (385, BASE)])
g('5', 600, [(478, CAP), (138, CAP), (138, 405)],
  cat(bez((138, 405), (300, 448), (468, 405), (482, 262)),
      bez((482, 262), (495, 108), (330, 28), (205, 55)),
      bez((205, 55), (152, 66), (118, 95), (102, 138))))
g('6', 600, ell(300, 238, 198, 196),
  bez((452, 588), (330, 672), (168, 560), (128, 360)),
  bez((128, 360), (112, 278), (112, 250), (118, 205)))
g('7', 600, [(92, CAP), (508, CAP), (268, BASE)])
g('8', 600, ell(300, 498, 168, 162), ell(300, 208, 198, 168))
g('9', 600, ell(300, 462, 198, 196),
  bez((148, 112), (270, 28), (432, 140), (472, 340)),
  bez((472, 340), (488, 422), (488, 450), (482, 495)))

# ---- punctuation & symbols ------------------------------------------
g(' ', 300)
g('.', 300)   # dot added per-weight below
g(',', 300, cat(bez((168, 92), (175, 20), (140, -52), (78, -88))))
g(':', 300)
g(';', 300, cat(bez((168, 92), (175, 20), (140, -52), (78, -88))))
g('!', 340, [(170, CAP), (170, 215)])
g('?', 540, cat(bez((128, 545), (175, 655), (385, 668), (442, 548)),
                bez((442, 548), (485, 458), (372, 400), (292, 330)),
                [(272, 248)]))
g("'", 280, [(140, CAP), (140, 470)])
g('"', 420, [(128, CAP), (128, 470)], [(292, CAP), (292, 470)])
g('‘', 280, bez((175, CAP), (120, 585), (105, 520), (118, 462)))
g('’', 280, bez((175, CAP), (120, 585), (105, 520), (118, 462)))
g('“', 420, bez((168, CAP), (112, 585), (98, 520), (110, 462)),
  bez((332, CAP), (276, 585), (262, 520), (274, 462)))
g('”', 420, bez((168, CAP), (112, 585), (98, 520), (110, 462)),
  bez((332, CAP), (276, 585), (262, 520), (274, 462)))
g('(', 380, arc(300, 350, 185, 335, 118, 242, 40))
g(')', 380, arc(80, 350, 185, 335, 62, -62, 40))
g('[', 360, [(285, CAP), (125, CAP), (125, BASE), (285, BASE)])
g(']', 360, [(75, CAP), (235, CAP), (235, BASE), (75, BASE)])
g('{', 400, cat(bez((320, CAP), (190, 640), (185, 520), (190, 455)),
                bez((190, 455), (192, 395), (140, 368), (88, 350)),
                bez((88, 350), (140, 332), (192, 305), (190, 245)),
                bez((190, 245), (185, 180), (190, 60), (320, BASE))))
g('}', 400, cat(bez((80, CAP), (210, 640), (215, 520), (210, 455)),
                bez((210, 455), (208, 395), (260, 368), (312, 350)),
                bez((312, 350), (260, 332), (208, 305), (210, 245)),
                bez((210, 245), (215, 180), (210, 60), (80, BASE))))
g('-', 380, [(72, 262), (308, 262)])
g('–', 520, [(72, 262), (448, 262)])
g('—', 820, [(52, 262), (768, 262)])
g('_', 560, [(42, -95), (518, -95)])
g('/', 460, [(368, 712), (92, -62)])
g('\\', 460, [(92, 712), (368, -62)])
g('|', 300, [(150, 712), (150, -62)])
g('&', 680, cat(bez((478, 128), (330, 300), (185, 420), (205, 548)),
                bez((205, 548), (222, 662), (392, 678), (438, 572)),
                bez((438, 572), (478, 480), (330, 360), (215, 262)),
                bez((215, 262), (105, 168), (105, 62), (215, 42)),
                bez((215, 42), (330, 22), (470, 95), (545, 185))),
  [(430, 215), (575, BASE)])
g('%', 920, ell(228, 512, 138, 142), ell(692, 188, 138, 142),
  [(742, 712), (178, -62)])
g('+', 560, [(92, 350), (468, 350)], [(280, 538), (280, 162)])
g('=', 560, [(92, 448), (468, 448)], [(92, 252), (468, 252)])
g('<', 560, [(448, 528), (128, 350), (448, 172)])
g('>', 560, [(112, 528), (432, 350), (112, 172)])
g('@', 940, ell(470, 350, 360, 312), ell(452, 330, 172, 178),
  cat([(624, 508), (624, 205)],
      bez((624, 205), (624, 105), (715, 78), (782, 152))))
g('#', 720, [(262, 712), (202, -62)], [(508, 712), (448, -62)],
  [(82, 452), (648, 452)], [(72, 238), (638, 238)])
g('*', 480, [(240, 668), (240, 372)], [(112, 594), (368, 446)],
  [(368, 594), (112, 446)])
g('°', 400, ell(200, 562, 105, 105))
g('×', 520, [(112, 512), (408, 188)], [(408, 512), (112, 188)])
g('…', 760)
g('•', 380)
g('·', 300)
g('→', 760, [(72, 350), (612, 350)], [(452, 518), (628, 350), (452, 182)])
g('←', 760, [(688, 350), (148, 350)], [(308, 518), (132, 350), (308, 182)])
g('↑', 560, [(280, 72), (280, 628)], [(112, 462), (280, 642), (448, 462)])
g('↓', 560, [(280, 628), (280, 72)], [(112, 238), (280, 58), (448, 238)])
g('✓', 620, [(78, 285), (228, 118), (542, 612)])
g('✕', 560, [(112, 572), (448, 128)], [(448, 572), (112, 128)])
g('©', 820, ell(410, 350, 330, 312), arc(428, 350, 168, 178, 52, 308, 48))
g('®', 760, ell(380, 392, 300, 278),
  [(292, 228), (292, 556)], [(292, 556), (428, 556)],
  arc(428, 462, 104, 94, 90, -90, 28), [(292, 368), (428, 368)],
  bez((410, 368), (462, 312), (498, 262), (532, 228)))
g('™', 900, [(42, 655), (318, 655)], [(180, 655), (180, 345)],
  [(368, 345), (368, 655), (558, 455), (748, 655), (748, 345)])
g('€', 620, arc(360, 350, 245, 305, 52, 308, 56),
  [(92, 428), (398, 428)], [(92, 272), (398, 272)])
g('£', 560, cat(bez((452, 548), (392, 662), (205, 668), (152, 548)),
                bez((152, 548), (118, 468), (168, 398), (168, 300)),
                [(168, BASE), (492, BASE)]), [(82, 338), (352, 338)])
g('¥', 640, [(72, CAP), (320, 365), (568, CAP)], [(320, 365), (320, BASE)],
  [(148, 428), (492, 428)], [(148, 282), (492, 282)])
g('$', 600, cat(bez((495, 555), (440, 650), (225, 675), (165, 560)),
                bez((165, 560), (115, 465), (215, 405), (325, 362)),
                bez((325, 362), (445, 320), (535, 280), (518, 178)),
                bez((518, 178), (500, 68), (320, 22), (155, 95))),
  [(312, 712), (312, -62)])
g('¢', 500, arc(282, 260, 188, 215, 50, 310, 52), [(262, 572), (262, -62)])
g('~', 560, cat(bez((62, 330), (150, 432), (262, 432), (348, 342)),
                bez((348, 342), (420, 268), (478, 278), (512, 330))))
g('^', 480, [(92, 448), (240, 638), (388, 448)])
g('`', 300, [(185, CAP), (118, 492)])
g('¡', 340, [(170, 485), (170, BASE)])
g('¿', 540, cat(bez((412, 155), (365, 45), (155, 32), (98, 152)),
                bez((98, 152), (55, 242), (168, 300), (248, 370)),
                [(268, 452)]))

# dots are weight-dependent; positions recorded here
DOTS = {'.': [(150, 88)], ':': [(150, 452), (150, 112)],
        ';': [(150, 452)], '!': [(170, 88)], '?': [(272, 88)],
        '…': [(128, 88), (380, 88), (632, 88)], '•': [(190, 262)],
        '·': [(150, 262)], '¡': [(170, 612)], '¿': [(268, 612)],
        'i': [(165, 618)], 'j': [(285, 618)]}

# ---- accented Latin (composed from base + original accent marks) ----
def accent(kind, cx, top):
    if kind == 'grave':
        return [[(cx + 62, top + 118), (cx - 48, top + 8)]]
    if kind == 'acute':
        return [[(cx - 58, top + 8), (cx + 58, top + 118)]]
    if kind == 'circ':
        return [[(cx - 88, top + 18), (cx, top + 118), (cx + 88, top + 18)]]
    if kind == 'tilde':
        return [cat(bez((cx - 92, top + 52), (cx - 42, top + 118),
                        (cx + 30, top + 118), (cx + 66, top + 62)),
                    bez((cx + 66, top + 62), (cx + 92, top + 22),
                        (cx + 118, top + 30), (cx + 128, top + 58)))]
    if kind == 'diaer':
        return None  # dots
    if kind == 'ring':
        return [ell(cx, top + 72, 58, 58)]
    if kind == 'cedilla':
        return [cat(bez((cx + 58, 28), (cx + 68, -58), (cx - 38, -88),
                        (cx - 82, -28)))]
    return []


ACCENTS = {'à': ('a', 'grave'), 'á': ('a', 'acute'), 'â': ('a', 'circ'),
           'ã': ('a', 'tilde'), 'ä': ('a', 'diaer'), 'å': ('a', 'ring'),
           'è': ('e', 'grave'), 'é': ('e', 'acute'), 'ê': ('e', 'circ'),
           'ë': ('e', 'diaer'), 'ì': ('i', 'grave'), 'í': ('i', 'acute'),
           'î': ('i', 'circ'), 'ï': ('i', 'diaer'), 'ò': ('o', 'grave'),
           'ó': ('o', 'acute'), 'ô': ('o', 'circ'), 'õ': ('o', 'tilde'),
           'ö': ('o', 'diaer'), 'ù': ('u', 'grave'), 'ú': ('u', 'acute'),
           'û': ('u', 'circ'), 'ü': ('u', 'diaer'), 'ý': ('y', 'acute'),
           'ÿ': ('y', 'diaer'), 'ñ': ('n', 'tilde'), 'ç': ('c', 'cedilla')}
for ch, (base, kind) in list(ACCENTS.items()):
    for c, b in ((ch, base), (ch.upper(), base.upper())):
        if c in G or b not in G:
            continue
        adv, shapes = G[b]
        cx = adv / 2
        top = (CAP if b.isupper() else XH) + 62
        extra = accent(kind, cx, top)
        G[c] = (adv, list(shapes) + (extra or []))
        if kind == 'diaer':
            DOTS[c] = [(cx - 82, top + 62), (cx + 82, top + 62)]
# dotted i/j accents sit on dotless stem
for c in 'ìíîïÌÍÎÏ':
    if c in DOTS and len(DOTS[c]) == 1 and c.islower():
        DOTS.pop(c)
g('æ', 860, ell(232, 260, 168, 215), [(400, XH), (400, BASE)],
  arc(612, 260, 178, 215, 8, 322, 56), [(438, 292), (782, 292)])
g('Æ', 900, [(58, BASE), (300, CAP), (542, BASE)], [(148, 240), (452, 240)],
  [(598, BASE), (598, CAP)], [(598, CAP), (848, CAP)],
  [(598, 355), (800, 355)], [(598, BASE), (858, BASE)])
g('œ', 880, ell(248, 260, 185, 215), arc(638, 260, 185, 215, 8, 322, 56),
  [(458, 292), (818, 292)])
g('Œ', 940, ell(268, 350, 215, 305), [(520, BASE), (520, CAP)],
  [(520, CAP), (878, CAP)], [(520, 355), (810, 355)],
  [(520, BASE), (888, BASE)])
g('ß', 560, [(118, ASC), (118, BASE)],
  cat(bez((118, 505), (268, 545), (432, 500), (428, 392)),
      bez((428, 392), (424, 300), (300, 262), (118, 258))),
  cat(bez((118, 258), (320, 252), (482, 205), (468, 122)),
      bez((468, 122), (452, 38), (250, 18), (128, 82))))
g('ø', 540, ell(270, 260, 192, 215), [(408, 512), (132, 8)])
g('Ø', 690, ell(345, 350, 255, 305), [(548, 688), (142, 12)])
g('ð', 560, ell(258, 260, 192, 215),
  cat(bez((450, 640), (420, 695), (300, 700), (238, 648)),
      [(450, 640), (450, BASE)]), [(338, 612), (528, 668)])
g('þ', 560, [(95, ASC), (95, DESC)], ell(305, 260, 192, 215))
g('Ð', 650, [(95, BASE), (95, CAP)],
  cat([(95, CAP), (295, CAP)], arc(295, 350, 262, 305, 90, -90), [(95, BASE)]),
  [(28, 350), (300, 350)])
g('Þ', 620, [(95, BASE), (95, CAP)],
  cat([(95, CAP), (330, CAP)], arc(330, 497, 212, 158, 90, -90), [(95, 340)]))

NAMES = {' ': 'space', '.': 'period', ',': 'comma', ':': 'colon',
         ';': 'semicolon', '!': 'exclam', '?': 'question',
         "'": 'quotesingle', '"': 'quotedbl', '(': 'parenleft',
         ')': 'parenright', '[': 'bracketleft', ']': 'bracketright',
         '{': 'braceleft', '}': 'braceright', '-': 'hyphen',
         '–': 'endash', '—': 'emdash', '_': 'underscore', '/': 'slash',
         '\\': 'backslash', '|': 'bar', '&': 'ampersand', '%': 'percent',
         '+': 'plus', '=': 'equal', '<': 'less', '>': 'greater',
         '@': 'at', '#': 'numbersign', '*': 'asterisk', '°': 'degree',
         '×': 'multiply', '…': 'ellipsis', '•': 'bullet',
         '·': 'periodcentered', '→': 'arrowright', '←': 'arrowleft',
         '↑': 'arrowup', '↓': 'arrowdown', '✓': 'checkmark',
         '✕': 'multiplicationx', '‘': 'quoteleft', '’': 'quoteright',
         '“': 'quotedblleft', '”': 'quotedblright', '©': 'copyright',
         '®': 'registered', '™': 'trademark', '€': 'Euro', '£': 'sterling',
         '¥': 'yen', '$': 'dollar', '¢': 'cent', '~': 'asciitilde',
         '^': 'asciicircum', '`': 'grave', '¡': 'exclamdown',
         '¿': 'questiondown'}


def glyph_name(ch):
    if ch in NAMES:
        return NAMES[ch]
    if ch.isascii() and ch.isalnum():
        return ch
    return 'uni%04X' % ord(ch)


def outline(shapes, ch, width):
    polys = []
    for s in shapes:
        if isinstance(s, tuple) and s[0] == 'fill':
            polys.append(Polygon(s[1]))
        else:
            polys.append(LineString(s).buffer(
                width / 2, cap_style=1, join_style=1, quad_segs=10))
    for cx, cy in DOTS.get(ch, []):
        r = width * 0.60
        polys.append(Polygon([(cx + r * math.cos(t), cy + r * math.sin(t))
                              for t in [i * math.pi / 16 for i in range(32)]]))
    if not polys:
        return None
    shape = unary_union(polys).simplify(1.6, preserve_topology=True)
    return shape


def draw_glyph(shape):
    pen = TTGlyphPen(None)
    if shape is None:
        return pen.glyph()
    geoms = shape.geoms if shape.geom_type == 'MultiPolygon' else [shape]
    for poly in geoms:
        for ring in [poly.exterior] + list(poly.interiors):
            pts = [(round(x), round(y)) for x, y in ring.coords[:-1]]
            if len(pts) < 3:
                continue
            pen.moveTo(pts[0])
            for p in pts[1:]:
                pen.lineTo(p)
            pen.closePath()
    return pen.glyph()


KERN = [('A', 'V', -62), ('A', 'W', -48), ('A', 'Y', -58), ('V', 'A', -62),
        ('W', 'A', -44), ('Y', 'A', -54), ('T', 'o', -52), ('T', 'a', -48),
        ('T', 'e', -44), ('T', 'r', -40), ('T', 'u', -40), ('T', 'y', -46),
        ('L', 'y', -42), ('L', 'v', -36), ('P', 'a', -30), ('F', 'a', -34),
        ('F', 'o', -30), ('r', '.', -36), ('r', ',', -36), ('v', '.', -30),
        ('w', '.', -26), ('y', '.', -34), ('y', ',', -34), ('.', '"', -30),
        (',', '"', -30), ('o', '.', -18), ('e', '.', -18)]


def build(style, width, weight_class, outdir):
    order = ['.notdef'] + [glyph_name(c) for c in G]
    cmap = {ord(c): glyph_name(c) for c in G}
    fb = FontBuilder(1000, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    glyphs, metrics = {}, {}
    # .notdef: rounded rectangle with aperture dot
    nd = outline([[(95, BASE), (505, BASE), (505, CAP), (95, CAP), (95, BASE)]],
                 '', width)
    glyphs['.notdef'] = draw_glyph(nd)
    metrics['.notdef'] = (600, 95 - width // 2)
    for ch, (adv, shapes) in G.items():
        shape = outline(shapes, ch, width)
        name = glyph_name(ch)
        glyphs[name] = draw_glyph(shape)
        lsb = round(shape.bounds[0]) if shape is not None else 0
        metrics[name] = (adv, lsb)
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=820, descent=-240, lineGap=90)
    full = 'Shutter Sans' + ('' if style == 'Regular' else ' ' + style)
    ps = 'ShutterSans-' + style
    fb.setupNameTable({
        'familyName': 'Shutter Sans', 'styleName': style,
        'uniqueFontIdentifier': 'ShutterSans 1.001;' + ps,
        'fullName': full, 'psName': ps, 'version': 'Version 1.001',
        'copyright': 'Copyright 2026 Haidar (Makerxm800). '
                     'Original typeface created for ShutterSight.',
        'manufacturer': 'ShutterSight', 'designer': 'ShutterSight',
        'description': 'Shutter Sans: an original geometric-humanist sans '
                       'drawn from scratch for the ShutterSight image viewer.',
        'licenseDescription': 'Free to use, copy and redistribute with '
                              'ShutterSight; see LICENSE.txt.',
        'typographicFamily': 'Shutter Sans', 'typographicSubfamily': style})
    fb.setupOS2(sTypoAscender=820, sTypoDescender=-240, sTypoLineGap=90,
                usWinAscent=880, usWinDescent=300,
                usWeightClass=weight_class, usWidthClass=5,
                fsType=0, sCapHeight=700, sxHeight=520,
                achVendID='SHUT')
    os2 = fb.font['OS/2']
    os2.version = 4  # fsSelection USE_TYPO_METRICS needs OS/2 v4+
    # USE_TYPO_METRICS (0x80) so Windows/DirectWrite uses the typo
    # ascender/descender instead of the Win metrics; plus the style bit.
    # Missing this (and zero unicode/codepage ranges) is the kind of
    # table sloppiness strict Windows font stacks reject or misrender.
    os2.fsSelection = 0x80 | (0x40 if style == 'Regular'
                              else (0x20 if style == 'Bold' else 0))
    os2.ulUnicodeRange1 = (1 << 0) | (1 << 1) | (1 << 2)  # Latin + Latin-1 + Ext-A
    os2.ulUnicodeRange2 = 0
    os2.ulUnicodeRange3 = 0
    os2.ulUnicodeRange4 = 0
    os2.ulCodePageRange1 = 1 << 0  # Windows-1252 Latin 1
    os2.ulCodePageRange2 = 0
    panose = os2.panose
    panose.bFamilyType = 2   # Latin Text
    panose.bSerifStyle = 11  # Normal Sans
    panose.bWeight = 5 if style == 'Regular' else (6 if style == 'SemiBold' else 8)
    panose.bProportion = 2
    panose.bContrast = 2
    panose.bStrokeVariation = 2
    panose.bArmStyle = 2
    panose.bLetterForm = 2
    panose.bMidline = 2
    panose.bXHeight = 4
    fb.font['head'].fontRevision = 1.001
    if style == 'Bold':
        fb.font['head'].macStyle = 1
    fb.setupPost()
    # No hinting instructions: ask renderers for smooth grayscale
    # instead of autohint grid-fitting, which distorts small UI text.
    from fontTools.ttLib import newTable
    gasp = newTable('gasp')
    gasp.version = 1
    gasp.gaspRange = {65535: 10}  # DOGRAY | SYMMETRIC_SMOOTHING
    fb.font['gasp'] = gasp
    fb.setupMaxp()
    # kerning via GPOS feature
    from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
    pairs = '\n'.join('pos %s %s %d;' % (glyph_name(a), glyph_name(b), v)
                      for a, b, v in KERN)
    addOpenTypeFeaturesFromString(
        fb.font, 'languagesystem DFLT dflt;\nlanguagesystem latn dflt;\n'
                 'feature kern {\n' + pairs + '\n} kern;\n')
    path = os.path.join(outdir, 'ShutterSans-%s.ttf' % style)
    fb.save(path)
    return path


if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else '.'
    os.makedirs(out, exist_ok=True)
    for style, width, wc in (('Regular', 84, 400), ('SemiBold', 106, 600),
                             ('Bold', 130, 700)):
        p = build(style, width, wc, out)
        print(p, os.path.getsize(p), 'bytes,', len(G), 'glyphs')
