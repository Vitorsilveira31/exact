package android.graphics;

import java.util.Iterator;

public class RegionIterator {
    private final Iterator<Rect> rest;
    public RegionIterator(Region region) { rest = region.boxes.iterator(); }
    public boolean next(Rect out) {
        if (!rest.hasNext()) return false;
        out.set(rest.next());
        return true;
    }
}
