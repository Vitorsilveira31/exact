"""Later drawings, which replace the ones in the other files. Accented letters follow their base letters."""
from draw import join, outline, oval, poly, rect

REDRAWN = frozenset('vxyVAXYýÿÁÀÂÄÃÅÝ+−±×÷≠EFÉÈÊË')


def draw(g):
    # Lighter, balanced diagonals and open joins on v x y V A X Y, matching w and W.
    g['v'] = outline("""
        M34 548 L130 548 L264 175 C280 128 293 84 302 52
        C311 84 324 128 340 175 L475 548 L566 548 L346 0 L254 0 Z""")
    g['y'] = outline("""
        M36 548 L132 548 L270 185 C286 141 299 98 311 64
        C323 100 336 142 351 185 L478 548 L570 548 L348 -37
        C301 -162 237 -224 148 -224 C98 -224 54 -207 18 -176 L50 -106
        C80 -132 112 -145 147 -145
        C196 -145 232 -108 259 -30 L268 -4 Z""")
    g['x'] = outline("""
        M38 0 L249 282 L52 548 L158 548 L301 351 L445 548 L547 548
        L349 284 L560 0 L454 0 L298 215 L140 0 Z""")
    g['V'] = outline("""
        M26 722 L122 722 L261 226 C277 169 290 109 301 62
        C312 109 325 169 341 226 L481 722 L574 722 L348 0 L252 0 Z""")
    g['A'] = outline("""
        M26 0 L254 722 L346 722 L574 0 L476 0 L423 188 L175 188 L120 0 Z
        M196 264 L402 264 L331 514 C319 558 309 604 300 650
        C291 604 281 558 269 514 Z""")
    g['X'] = outline("""
        M32 0 L250 369 L44 722 L148 722 L301 455 L456 722 L556 722
        L349 373 L568 0 L462 0 L298 286 L132 0 Z""")
    g['Y'] = outline("""
        M28 722 L128 722 L274 424 C286 399 295 377 301 356
        C307 377 316 399 328 424 L476 722 L572 722 L360 304
        C351 286 346 270 346 250 L346 0 L254 0 L254 250
        C254 270 249 286 240 304 Z""")

    # Square, matching-weight arithmetic operators and a finer slash on ≠.
    g['−'] = rect(77, 273, 523, 347)
    g['+'] = join(g['−'], rect(262, 87, 338, 533))
    g['÷'] = join(g['−'], oval(300, 108, 60, 61), oval(300, 512, 60, 61))
    g['±'] = join(rect(77, 0, 523, 72), rect(77, 334, 523, 406),
                  rect(263, 154, 337, 586))
    g['×'] = join(poly(96, 463, 147, 514, 504, 157, 453, 106),
                  poly(96, 157, 147, 106, 504, 463, 453, 514))
    g['≠'] = join(g['='], poly(124, 46, 402, 574, 476, 574, 198, 46))

    # Trimmer middle bars on E and F, with F's bar raised to align with E and H.
    g['E'] = outline("""
        M84 0 L84 722 L534 722 L534 641 L180 641
        L180 414 L456 414 L456 336 L180 336 L180 81 L544 81 L544 0 Z""")
    g['F'] = outline("""
        M98 0 L98 722 L554 722 L554 640 L194 640
        L194 408 L474 408 L474 330 L194 330 L194 0 Z""")
