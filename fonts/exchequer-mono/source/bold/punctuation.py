"""Bold punctuation. Delimiters turn about 320, math signs sit at 310."""
import math
from draw import cut, join, mirror, move, outline, oval, poly, rect, turn


def draw(g):
    # The belly takes the weight and the tips keep their fine cut.
    g['('] = outline("""
        M442 800 L498 741 C386 628 318 476 318 320
        C318 164 386 12 498 -101 L442 -160
        C276 -28 184 134 184 320 C184 506 276 668 442 800 Z""")
    g[')'] = mirror(g['('])
    g['['] = outline("""
        M186 -142 L186 782 L486 782 L486 690 L304 690
        L304 -50 L486 -50 L486 -142 Z""")
    g[']'] = mirror(g['['])
    g['{'] = outline("""
        M520 782 L520 686 L494 686
        C408 686 368 646 368 574 L368 512
        C368 404 336 348 250 320
        C336 292 368 236 368 128 L368 66
        C368 -6 408 -46 494 -46
        L520 -46 L520 -142 L472 -142
        C318 -142 242 -70 242 56 L242 128
        C242 226 202 276 84 280 L84 360
        C202 364 242 414 242 512 L242 584
        C242 710 318 782 472 782 Z""")
    g['}'] = mirror(g['{'])
    g['|'] = rect(240, -142, 360, 782)
    g['/'] = poly(42, -118, 440, 778, 558, 778, 160, -118)
    g[chr(92)] = mirror(g['/'])

    dot = oval(300, 82, 92, 93)
    comma = outline("""
        M150 -122 C206 -82 238 -44 248 -8
        C216 6 196 36 196 78 C196 134 238 175 298 175
        C364 175 406 130 406 58 C406 -34 338 -116 208 -186 Z""")
    g['.'] = dot
    g[','] = comma
    g[':'] = join(dot, move(dot, 0, 390))
    g[';'] = join(comma, move(dot, 0, 390))
    g['!'] = join(poly(218, 722, 382, 722, 352, 250, 248, 250), dot)
    g['?'] = join("""
        M62 632 C122 700 208 736 310 736 C450 736 546 660 546 546
        C546 456 492 402 420 350 C384 324 368 300 368 266
        L368 250 L234 250 L234 278 C234 350 264 394 326 440
        C378 478 398 504 398 542 C398 592 360 624 302 624
        C246 624 192 600 146 550 Z""", dot)
    g['¡'] = turn(g['!'], y=274)
    g['¿'] = turn(g['?'], y=274)
    g["'"] = poly(228, 762, 372, 762, 350, 474, 250, 474)
    tick = poly(240, 762, 360, 762, 342, 474, 258, 474)
    g['"'] = join(move(tick, -108, 0), move(tick, 108, 0))
    g[chr(96)] = poly(130, 778, 288, 778, 440, 560, 324, 560)

    q = outline("""
        M184 486 C228 520 251 554 258 586
        C230 598 211 628 211 666 C211 717 247 754 300 754
        C357 754 394 713 394 649 C394 564 336 489 232 430 Z""")
    g['’'] = q
    g['‘'] = turn(q, y=598)
    # A slimmer pair, with a clear slot between the two heads.
    q = outline("""
        M196 484 C236 518 256 552 262 584
        C236 596 218 624 218 662 C218 712 252 750 300 750
        C352 750 386 710 386 646 C386 562 334 490 240 430 Z""")
    g['”'] = join(move(q, -114, 0), move(q, 116, 0))
    g['“'] = turn(g['”'], y=598)
    chevron = angle(274, 250, left=32, right=274, weight=96, nose=34)
    g['«'] = join(chevron, move(chevron, 268, 0))
    g['»'] = mirror(g['«'])
    g['…'] = join(*(oval(x, 60, 68, 70) for x in (96, 300, 504)))
    g['·'] = move(dot, 0, 228)
    g['•'] = oval(300, 310, 162)
    g['°'] = cut(oval(300, 562, 174, 174), oval(300, 562, 80, 81))

    g['-'] = rect(74, 256, 526, 364)
    g['–'] = rect(48, 220, 552, 328)
    g['—'] = rect(6, 220, 594, 328)
    g['−'] = rect(64, 256, 536, 364)
    g['+'] = join(g['−'], rect(245, 80, 355, 540))
    g['='] = join(rect(56, 147, 544, 251), rect(56, 369, 544, 473))
    g['<'] = angle(310, 244)
    g['>'] = mirror(g['<'])
    g['^'] = caret(726, 372)

    # The arms swell outwards, so the middle is a crossing and not a blot.
    ray = poly(247, 548, 353, 548, 327, 310, 353, 72, 247, 72, 273, 310)
    t = math.sqrt(.75)
    g['*'] = join(ray, ray.transform(.5, t, -t, .5, 150+310*t, 155-300*t),
                  ray.transform(.5, -t, t, .5, 150-310*t, 155+300*t))
    g['~'] = outline("""
        M32 260 C68 364 124 417 200 417
        C290 417 346 310 408 310 C442 310 466 338 484 388
        L570 362 C534 256 478 203 402 203
        C312 203 256 310 192 310 C158 310 134 282 116 234 Z""")

    g['±'] = join(rect(64, 0, 536, 102), rect(64, 332, 536, 436), rect(247, 164, 353, 604))
    g['×'] = join(poly(84, 452, 158, 526, 516, 168, 442, 94),
                  poly(84, 168, 158, 94, 516, 452, 442, 526))
    g['÷'] = join(g['−'], oval(300, 104, 79, 80), oval(300, 516, 79, 80))
    wave = outline("""
        M38 272 C72 358 124 398 198 398
        C284 398 342 312 406 312 C438 312 462 334 480 376
        L564 350 C530 262 478 222 402 222
        C316 222 258 308 194 308 C160 308 136 286 120 246 Z""")
    g['≈'] = join(move(wave, 0, 106), move(wave, 0, -106))
    g['≠'] = join(g['='], poly(108, 40, 386, 580, 494, 580, 216, 40))
    g['≤'] = join(angle(396, 206, weight=104), rect(58, 0, 538, 102))
    g['≥'] = mirror(g['≤'])
    g['¬'] = poly(56, 322, 56, 430, 544, 430, 544, 142, 430, 142, 430, 322)
    g['→'] = outline("""
        M22 258 L22 362 L316 362 L404 358
        L264 504 L338 576 L584 310 L338 44 L264 116 L404 262 L316 258 Z""")
    g['←'] = mirror(g['→'])
    g['↑'] = outline("""
        M246 0 L246 470 L250 562 L104 412 L32 484
        L300 733 L568 484 L496 412 L350 562 L354 470 L354 0 Z""")
    g['↓'] = turn(g['↑'], y=361)
    g['✓'] = poly(4, 280, 108, 354, 224, 184, 476, 668, 596, 604, 238, -16)


def angle(middle, rise, left=56, right=538, weight=106, nose=38):
    """Even arms, a small blunt nose, and ends cut square to the stroke."""
    run = right - left
    size = math.hypot(run, rise)
    dx, dy = run / size, rise / size
    ax, ay = right - weight * dy, middle + nose / 2 + (run - weight * dy) * dy / dx
    bx, by = right, ay - weight * dx
    inner = right - (by - middle) * dx / dy
    points = ((left, middle - nose / 2), (left, middle + nose / 2), (ax, ay), (bx, by),
              (inner, middle), (bx, 2 * middle - by), (ax, 2 * middle - ay))
    return poly(*(round(v) for point in points for v in point))


def caret(top, base, half_w=258, weight=106, nose=54):
    """A full-width caret whose arms match < and >."""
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
