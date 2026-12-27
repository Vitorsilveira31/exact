package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Shader;

// apps/frame/modules/camera/android/Sample.kt, in the original 900 × 1200 coordinates.
final class Landscape {
    private final Bitmap image = Bitmap.createBitmap(900, 1200, Bitmap.Config.ARGB_8888);
    private final Canvas canvas = new Canvas(image);
    private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);

    private void gradient(int top, int bottom, int y, int height) {
        ink.setShader(new LinearGradient(0, y, 0, y + height, top | 0xff000000,
                bottom | 0xff000000, Shader.TileMode.CLAMP));
        canvas.drawRect(0, y, 900, y + height, ink);
        ink.setShader(null);
    }

    private void shape(int color, int... xy) {
        ink.setColor(color | 0xff000000);
        Path path = new Path();
        path.moveTo(xy[0], xy[1]);
        for (int i = 2; i < xy.length; i += 2) path.lineTo(xy[i], xy[i + 1]);
        path.close();
        canvas.drawPath(path, ink);
    }

    Bitmap draw() {
        gradient(0xF89578, 0xFFE7A4, 0, 662);
        ink.setColor(0xFFFF4F27);
        canvas.drawCircle(568f, 324f, 150f, ink);
        for (int[] bird : new int[][]{{211,310},{268,256},{322,292}}) {
            int x = bird[0], y = bird[1];
            shape(0x382D44, x - 25, y - 10, x - 5, y - 5, x, y, x + 6, y - 9,
                x + 25, y - 16, x + 9, y - 5, x, y + 7);
        }
        shape(0xCD7180, 0, 498, 218, 411, 327, 462, 408, 439, 492, 490, 553, 483, 677, 418, 768, 451,
            900, 390, 900, 670, 0, 670);
        shape(0x92557D, 0, 519, 164, 487, 225, 514, 335, 493, 429, 551, 538, 580, 715, 492, 753, 496,
            900, 445, 900, 670, 0, 670);
        shape(0x574675, 0, 396, 142, 487, 192, 501, 260, 559, 369, 578, 468, 640, 557, 646, 740, 541,
            900, 518, 900, 670, 0, 670);
        shape(0x28375A, 0, 490, 105, 522, 169, 585, 268, 605, 431, 668, 0, 668);
        shape(0x29394F, 900, 485, 834, 537, 792, 584, 692, 612, 628, 668, 900, 668);
        gradient(0x5BC1B6, 0x056577, 662, 538);
        for (int i = 0; i < 24; i++) {
            int y = 665 + i * 9 + i * i / 2;
            int x = 529 + i * 53 % 89;
            int half = 55 + i * 11 % 90;
            shape(i < 12 ? 0xFFE69D : 0xFBA26A, x - half, y, x + half, y - 2,
                x + half / 2, y + 6, x - half * 3 / 5, y + 8);
        }
        shape(0x144059, 0, 670, 398, 670, 220, 689, 306, 698, 155, 706, 211, 726, 0, 777);
        shape(0x22506B, 900, 670, 671, 670, 783, 687, 729, 697, 900, 732);
        shape(0xFEF3CC, 325, 638, 325, 812, 207, 812);
        shape(0xFF6336, 337, 676, 408, 810, 337, 810);
        shape(0x172F41, 189, 824, 430, 824, 384, 851, 225, 851);
        shape(0x96D8C5, 190, 859, 438, 856, 231, 869);
        shape(0xFCDE9E, 262, 884, 350, 879, 313, 890, 357, 905, 257, 901);
        shape(0x0A4957, 0, 911, 85, 939, 181, 1029, 320, 1084, 425, 1200, 0, 1200);
        shape(0x152E3E, 900, 803, 814, 882, 791, 975, 658, 1028, 592, 1097, 423, 1158, 402, 1200, 900, 1200);
        shape(0x10293B, 0, 948, 83, 980, 156, 1090, 342, 1155, 408, 1200, 0, 1200);
        return image;
    }
}
