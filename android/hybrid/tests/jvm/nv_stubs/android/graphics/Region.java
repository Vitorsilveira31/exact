package android.graphics;

import java.util.ArrayList;
import java.util.List;

/** The boxes of a path inside one box. */
public class Region {
    final List<Rect> boxes = new ArrayList<>();

    public Region() {}
    public Region(int left, int top, int right, int bottom) { boxes.add(new Rect(left, top, right, bottom)); }

    public boolean setPath(Path path, Region clip) {
        boxes.clear();
        var edge = clip.boxes.get(0);
        for (var shape : path.rects) {
            var box = new Rect(Math.max(edge.left, Math.round(shape.left)), Math.max(edge.top, Math.round(shape.top)),
                    Math.min(edge.right, Math.round(shape.right)), Math.min(edge.bottom, Math.round(shape.bottom)));
            if (box.left < box.right && box.top < box.bottom) boxes.add(box);
        }
        return !boxes.isEmpty();
    }
}
