"""Single-cell letters with their own stems, shoulders or terminals."""
from draw import cut, join, move, outline, oval, poly, rect, scale


def draw(g):
    # The cross-stroke needs a little more room outside D. Take the space
    # out of the counter, keeping both the upright and the curve full.
    g['Ð'] = g['Đ'] = join("""
        M95 0 L95 722 L257 722 C451 722 574 593 574 379
        C574 139 440 0 246 0 Z
        M191 80 L244 80 C381 80 474 180 474 373
        C474 545 390 642 254 642 L191 642 Z""", rect(17, 334, 333, 408))
    g['ð'] = join("""
        M143 731 L181 799 C418 696 549 501 549 286
        C549 112 442 -13 289 -13 C146 -13 51 92 51 247
        C51 407 155 526 293 526 C345 526 391 508 422 477
        C374 585 275 675 143 731 Z
        M441 372 C414 422 363 450 304 450
        C215 450 149 369 149 247 C149 137 204 65 286 65
        C389 65 453 150 453 282 C453 313 449 346 441 372 Z""",
        poly(160, 605, 420, 808, 457, 761, 197, 558))

    # Thorn spans the distance from b to p. In the capital the bowl
    # floats between a short top and bottom extension of the stem.
    g['þ'] = join(g['p'], poly(75, 400, 75, 762, 169, 770, 169, 400))
    g['Þ'] = outline("""
        M82 0 L82 722 L178 722 L178 599 L288 599
        C455 599 559 523 559 381 C559 226 446 134 278 134
        L178 134 L178 0 Z
        M178 214 L278 214 C390 214 461 273 461 375
        C461 470 398 520 283 520 L178 520 Z""")

    # A broader crown and a straight diagonal distinguish the capital
    # from the two quick turns in the lowercase sharp s.
    g['ẞ'] = outline("""
        M44 0 L44 463 C44 630 149 735 313 735
        C427 735 506 682 547 591 L363 390
        C491 358 572 289 572 186 C572 71 477 -13 341 -13
        C287 -13 236 0 197 23 L225 101 C260 82 297 69 337 69
        C419 69 472 117 472 183 C472 258 400 307 251 337
        L251 407 L431 606 C405 637 364 654 311 654
        C209 654 141 581 141 465 L141 0 Z""")

    # Turn the right stroke of both engs into the sweep of j.
    g['ŋ'] = outline("""
        M75 0 L75 543 L153 553 L161 441
        C201 518 271 561 348 561 C462 561 527 483 527 345
        L527 9 C527 -140 451 -224 315 -224
        C257 -224 202 -209 159 -184 L185 -111
        C223 -132 264 -145 307 -145 C390 -145 433 -92 433 7
        L433 330 C433 426 397 479 326 479
        C260 479 199 424 169 344 L169 0 Z""")
    g['Ŋ'] = outline("""
        M69 0 L69 722 L169 722 L395 246
        C418 199 438 153 454 112 C448 182 446 256 446 323
        L446 722 L531 722 L531 9 C531 -140 459 -224 325 -224
        C271 -224 222 -211 182 -188 L207 -115
        C240 -134 278 -145 320 -145 C397 -145 440 -93 440 0
        L205 476 C182 523 162 569 146 610
        C152 540 154 466 154 399 L154 0 Z""")

    # Keep the flag and flat landing of i quite separate from j.
    g['ĳ'] = join(poly(26, 0, 26, 70, 127, 70, 127, 477, 30, 473,
                       30, 540, 211, 552, 211, 70, 296, 70, 296, 0),
                  oval(169, 722, 58, 60), oval(458, 722, 58, 60), """
        M327 474 L327 540 L500 552 L500 -6
        C500 -144 427 -224 300 -224 C239 -224 183 -209 143 -184
        L168 -116 C206 -137 246 -149 290 -149
        C373 -149 416 -99 416 -5 L416 478 Z""")
    # Leave a channel at both ends of the I, and room after J in ĲS.
    g['Ĳ'] = join(rect(35, 0, 191, 68), rect(71, 60, 155, 665),
                  rect(35, 654, 191, 722), """
        M330 650 L330 722 L536 722 L536 205
        C536 60 484 -13 394 -13 C363 -13 338 4 321 33
        L357 96 C368 77 379 65 392 65
        C429 65 448 113 448 202 L448 650 Z""")
    g['ĸ'] = outline("""
        M79 0 L79 543 L173 553 L173 292 L426 548 L545 548
        L315 325 L572 0 L453 0 L249 267 L173 190 L173 0 Z""")
    g['ſ'] = outline("""
        M216 0 L216 473 L116 473 L116 541 L216 548 L216 566
        C216 700 303 786 432 786 C481 786 530 776 567 757
        L545 686 C510 701 472 708 435 708
        C359 708 310 651 310 570 L310 0 Z""")

    # The upper bars sit in the clear above the shoulders.
    g['đ'] = join(move(g['d'], -18, 0), rect(268, 618, 580, 686))
    g['ħ'] = join(move(g['h'], 18, 0), rect(20, 618, 332, 686))
    g['Ħ'] = join(rect(89, 0, 182, 722), rect(418, 0, 511, 722),
                  rect(165, 332, 435, 412), rect(20, 535, 580, 605))
    g['Ŧ'] = join(g['T'], rect(102, 319, 498, 395))
    g['ŧ'] = join(g['t'], rect(49, 267, 467, 337))
    g['Ł'] = join(move(g['L'], 15, 0), poly(12, 255, 12, 340, 395, 543, 395, 458))
    g['ł'] = join(g['l'], poly(62, 249, 62, 332, 458, 545, 458, 462))
    # In ĿL and ŀl the point falls between the two uprights.
    g['Ŀ'] = join(g['L'], move(g['·'], 155, 0))
    g['ŀ'] = join(g['l'], move(g['·'], 214, 0))

    # The mark starts almost upright, then sweeps towards the stem.
    # Tuck it over the crossbar of t and draw a narrower bowl for ď.
    side = outline("""
        M0 13 C19 79 26 152 26 229 L130 237
        C124 151 96 63 56 -5 Z""")
    g['Ľ'] = join(g['L'], move(side, 288, 490))
    g['ľ'] = join(g['l'], move(side, 370, 538))
    g['ť'] = join(cut(g['t'], rect(466, 460, 530, 560)), """
        M404 656 C422 696 430 728 434 770 L531 778
        C523 717 495 685 459 640 Z""")
    g['ď'] = join("""
        M475 556 C487 629 490 702 490 771 L562 779
        C559 693 545 611 523 538 Z""", """
        M392 770 L392 0 L319 0 L311 104
        C287 36 244 -13 184 -13 C84 -13 22 94 22 252
        C22 430 99 561 205 561 C253 561 288 530 307 481 L307 762 Z
        M307 394 C288 449 259 483 214 483
        C152 483 109 392 109 259 C109 143 143 67 202 67
        C249 67 286 119 307 198 Z""")

    apostrophe = move(scale(g['’'], .77, .87, 200, 462), -184, 66)
    g['ŉ'] = join(apostrophe, """
        M182 0 L182 543 L257 553 L265 444
        C296 518 356 561 422 561 C523 561 577 483 577 345
        L577 0 L489 0 L489 330
        C489 426 460 479 401 479 C344 479 294 424 270 344 L270 0 Z""")
