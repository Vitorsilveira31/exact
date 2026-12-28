"""Punctuation. Delimiters turn about 320, math signs sit at 310."""
import math
from draw import cut, join, mirror, move, outline, oval, poly, rect, scale, turn


def draw(g):
    # Drawn like a bow: full at the belly, fine at the tips.
    g['('] = outline("""
        M452 800 L488 759 C368 638 302 482 302 320
        C302 158 368 2 488 -119 L452 -160
        C302 -28 214 134 214 320 C214 506 302 668 452 800 Z""")
    g[')'] = mirror(g['('])
    g['['] = outline("""
        M212 -142 L212 782 L474 782 L474 718 L288 718
        L288 -78 L474 -78 L474 -142 Z""")
    g[']'] = mirror(g['['])
    # Longer curves run into the waist of the braces and a finer nose leaves it.
    g['{'] = outline("""
        M508 782 L508 712 L482 712
        C400 712 350 664 350 582 L350 520
        C350 398 318 346 226 320
        C318 294 350 242 350 120 L350 58
        C350 -24 400 -72 482 -72
        L508 -72 L508 -142 L470 -142
        C342 -142 268 -66 268 54 L268 122
        C268 236 226 288 106 295 L106 345
        C226 352 268 404 268 518 L268 586
        C268 706 342 782 470 782 Z""")
    g['}'] = mirror(g['{'])
    g['|'] = rect(263, -142, 337, 782)
    g['/'] = poly(62, -118, 462, 778, 538, 778, 138, -118)
    g[chr(92)] = mirror(g['/'])

    dot = oval(300,64,72,73)
    comma = outline("""
        M177 -115 C230 -70 261 -28 271 4
        C239 12 219 37 219 70 C219 110 251 142 297 142
        C346 142 377 106 377 51 C377 -19 320 -98 220 -165 Z""")
    g['.'] = dot
    g[','] = comma
    g[':'] = join(dot, move(dot,0,422))
    g[';'] = join(comma, move(dot,0,422))
    g['!'] = join(poly(245,722,355,722,338,228,262,228),dot)
    g['?'] = join("""
        M79 639 C134 700 216 735 307 735 C434 735 524 662 524 556
        C524 468 473 415 400 359 C355 324 338 292 338 246
        L338 228 L255 228 L255 253 C255 327 282 371 343 420
        C401 467 424 500 424 549 C424 612 376 654 302 654
        C239 654 178 626 131 576 Z""",dot)
    g['¡'] = turn(g['!'],y=274)
    g['¿'] = turn(g['?'],y=274)
    g["'"] = poly(253, 762, 347, 762, 331, 486, 269, 486)
    g['"'] = join(move(g["'"], -98, 0), move(g["'"], 98, 0))
    g[chr(96)] = poly(158, 770, 264, 770, 421, 556, 341, 556)
    q = outline("""
        M200 494 C243 536 268 580 276 622
        C250 630 233 652 233 682 C233 719 261 748 299 748
        C341 748 366 714 366 668 C366 598 314 520 234 462 Z""")
    g['’'] = q
    g['‘'] = turn(q, y=604)
    g['”'] = join(move(q, -104, 0), move(q, 104, 0))
    g['“'] = turn(g['”'], y=604)
    chevron = angle(274, 262, left=66, right=274, weight=69, nose=24)
    g['«'] = join(chevron, move(chevron, 244, 0))
    g['»'] = mirror(g['«'])
    g['…'] = join(*(oval(x,49,53,55) for x in (98,300,502)))
    g['·'] = move(dot,0,246)
    g['•'] = oval(300,310,144)
    g['°'] = cut(oval(300,572,162,163),oval(300,572,95,97))

    g['-'] = rect(88, 273, 512, 347)
    g['–'] = rect(62,238,538,310)
    g['—'] = rect(6,238,594,310)
    g['−'] = rect(58,271,542,349)
    g['+'] = join(g['−'],rect(259,66,341,554))
    g['='] = join(rect(67,173,533,248),rect(67,372,533,447))
    g['<'] = angle(310, 246)
    g['>'] = mirror(g['<'])
    g['^'] = caret(724, 378)

    # Slimmer, slightly longer arms leave light between them at the centre.
    ray = poly(266, 540, 334, 540, 322, 310, 334, 80, 266, 80, 278, 310)
    t = math.sqrt(.75)
    g['*'] = join(ray,ray.transform(.5,t,-t,.5,150+310*t,155-300*t),
                  ray.transform(.5,-t,t,.5,150-310*t,155+300*t))
    g['~'] = outline("""
        M48 264 C83 354 132 404 196 404
        C282 404 338 286 404 286 C442 286 471 320 491 374
        L552 356 C517 266 468 216 404 216
        C318 216 262 334 196 334 C158 334 129 300 109 246 Z""")

    g['±'] = join(rect(65,0,535,74),rect(65,353,535,427),rect(262,157,338,623))
    g['×'] = join(poly(77,479,131,533,523,141,469,87),
                  poly(77,141,131,87,523,479,469,533))
    g['÷'] = join(g['−'],oval(300,96,65,66),oval(300,524,65,66))
    wave = scale(g['~'],.98,.85,300,310)
    g['≈'] = join(move(wave,0,103),move(wave,0,-103))
    g['≠'] = join(g['='],poly(112,36,400,584,488,584,200,36))
    g['≤'] = join(angle(374, 220), rect(72, 0, 510, 70))
    g['≥'] = mirror(g['≤'])
    g['¬'] = poly(65,349,65,423,535,423,535,152,459,152,459,349)
    g['→'] = outline("""
        M34 273 L34 347 L346 347 L437 344
        L288 501 L339 551 L570 310 L339 69 L288 119 L437 276 L346 273 Z""")
    g['←'] = mirror(g['→'])
    g['↑'] = outline("""
        M261 0 L261 498 L264 594 L100 436 L49 490
        L300 733 L551 490 L500 436 L336 594 L339 498 L339 0 Z""")
    g['↓'] = turn(g['↑'],y=361)
    g['✓'] = poly(20,285,92,337,222,141,505,650,585,606,232,0)


def angle(middle, rise, left=72, right=508, weight=77, nose=26):
    """A left angle bracket: even arms, a small blunt nose, ends cut square to the stroke."""
    run = right - left
    size = math.hypot(run, rise)
    dx, dy = run / size, rise / size
    ax, ay = right - weight * dy, middle + nose / 2 + (run - weight * dy) * dy / dx
    bx, by = right, ay - weight * dx
    # The inner line runs parallel to the outer one, a full stroke away.
    inner = right - (by - middle) * dx / dy
    points = ((left, middle - nose / 2), (left, middle + nose / 2), (ax, ay), (bx, by),
              (inner, middle), (bx, 2 * middle - by), (ax, 2 * middle - ay))
    return poly(*(round(v) for point in points for v in point))


def caret(top, base, half_w=236, weight=76, nose=34):
    """A full-width caret with a crisp apex and even arms matching < and >."""
    run = half_w - nose / 2
    rise = top - base
    size = math.hypot(run, rise)
    dx, dy = run / size, rise / size
    y_in = top - (weight - dy * (nose / 2)) / dx
    fw = weight / dy
    pts = (300 - half_w, base, 300 - nose / 2, top, 300 + nose / 2, top,
           300 + half_w, base, 300 + half_w - fw, base, 300, y_in,
           300 - half_w + fw, base)
    return poly(*(round(v) for v in pts))
