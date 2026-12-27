package dev.exact.c23;

import android.graphics.*;
import android.os.Build;
import android.view.View;
import android.widget.ImageView;
import java.util.HashMap;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import static dev.exact.c23.Forma.number;

// The filter graph runs only when the SVG's inputs change. Restrict every
// intermediate to the output viewport, even for a huge authored region.
final class SvgEffects {
    private static final Pattern CSS = Pattern.compile("([a-z-]+)\\(((?:rgba\\([^)]*\\)|[^()])*)\\)");

    static BlendMode blend(String name) {
        switch (name) {
            case "multiply": return BlendMode.MULTIPLY;
            case "screen": return BlendMode.SCREEN;
            case "overlay": return BlendMode.OVERLAY;
            case "luminosity": return BlendMode.LUMINOSITY;
            case "difference": return BlendMode.DIFFERENCE;
            default: return BlendMode.SRC_OVER;
        }
    }

    private static ColorMatrix matrix(String op, float v) {
        ColorMatrix m = new ColorMatrix();
        switch (op) {
            case "brightness": m.setScale(v, v, v, 1); break;
            case "grayscale": m.setSaturation(1 - v); break;
            case "saturate": m.setSaturation(v); break;
            case "contrast":
            case "invert":
                if (op.equals("invert")) v = 1 - 2 * v;
                float offset = 127.5f * (1 - v);
                m.set(new float[]{v,0,0,0,offset, 0,v,0,0,offset, 0,0,v,0,offset, 0,0,0,1,0});
                break;
            case "opacity": m.setScale(1,1,1,v); break;
            case "sepia":
                m.set(new float[]{1-.607f*v,.769f*v,.189f*v,0,0, .349f*v,1-.314f*v,.168f*v,0,0,
                        .272f*v,.534f*v,1-.869f*v,0,0, 0,0,0,1,0});
                break;
            case "hueRotate":
            case "hue-rotate":
                float c = (float) Math.cos(Math.toRadians(v)), s = (float) Math.sin(Math.toRadians(v));
                m.set(new float[]{
                        .213f+.787f*c-.213f*s,.715f-.715f*c-.715f*s,.072f-.072f*c+.928f*s,0,0,
                        .213f-.213f*c+.143f*s,.715f+.285f*c+.140f*s,.072f-.072f*c-.283f*s,0,0,
                        .213f-.213f*c-.787f*s,.715f-.715f*c+.715f*s,.072f+.928f*c+.072f*s,0,0,
                        0,0,0,1,0});
                break;
            case "luminanceToAlpha":
                m.set(new float[]{0,0,0,0,0, 0,0,0,0,0, 0,0,0,0,0, .2126f,.7152f,.0722f,0,0});
                break;
        }
        return m;
    }

    static void style(View v, String filter) {
        if (filter.isEmpty()) return;
        ColorMatrix sum = new ColorMatrix();
        Matcher m = CSS.matcher(filter);
        float d = v.getResources().getDisplayMetrics().density;
        while (m.find()) {
            String op = m.group(1), args = m.group(2);
            float value = number(args.replace("deg", ""));
            if (op.equals("blur") && Build.VERSION.SDK_INT >= 31 && value > 0)
                v.setRenderEffect(RenderEffect.createBlurEffect(value*d, value*d, Shader.TileMode.DECAL));
            else sum.postConcat(matrix(op, value));
        }
        ColorMatrixColorFilter effect = new ColorMatrixColorFilter(sum);
        if (v instanceof ImageView) ((ImageView) v).setColorFilter(effect);
        else {
            Paint paint = new Paint();
            paint.setColorFilter(effect);
            v.setLayerType(View.LAYER_TYPE_HARDWARE, paint);
        }
    }

    private static Bitmap blank(Bitmap src) {
        return Bitmap.createBitmap(src.getWidth(), src.getHeight(), Bitmap.Config.ARGB_8888);
    }

    private static Bitmap color(Bitmap src, ColorFilter filter) {
        Bitmap dest = blank(src);
        Paint paint = new Paint();
        paint.setColorFilter(filter);
        new Canvas(dest).drawBitmap(src, 0, 0, paint);
        return dest;
    }

    private static Bitmap monochrome(Bitmap src, int color) {
        return color(src, new PorterDuffColorFilter(color, PorterDuff.Mode.SRC_IN));
    }

    private static Bitmap shift(Bitmap src, float dx, float dy) {
        Bitmap dest = blank(src);
        new Canvas(dest).drawBitmap(src, dx, dy, new Paint(Paint.FILTER_BITMAP_FLAG));
        return dest;
    }

    private static Bitmap stack(Bitmap lower, Bitmap upper, BlendMode mode) {
        Bitmap dest = lower.copy(Bitmap.Config.ARGB_8888, true);
        Paint paint = new Paint();
        paint.setBlendMode(mode);
        new Canvas(dest).drawBitmap(upper, 0, 0, paint);
        return dest;
    }

    private static int clamp(int x, int low, int high) { return Math.max(low, Math.min(high, x)); }

    private static int byteValue(float channel) { return clamp(Math.round(channel), 0, 255); }

    private static int[] pixels(Bitmap src) {
        int[] data = new int[src.getWidth()*src.getHeight()];
        src.getPixels(data, 0, src.getWidth(), 0, 0, src.getWidth(), src.getHeight());
        return data;
    }

    private static Bitmap bitmap(Bitmap src, int[] data) {
        Bitmap dest = blank(src);
        dest.setPixels(data, 0, src.getWidth(), 0, 0, src.getWidth(), src.getHeight());
        return dest;
    }

    private static Bitmap gaussian(Bitmap src, float sx, float sy) {
        int w = src.getWidth(), h = src.getHeight();
        int[] in = pixels(src), out = new int[in.length];
        for (int axis = 0; axis < 2; axis++) {
            float sigma = axis == 0 ? sx : sy;
            if (sigma <= 0) continue;
            int r = Math.min(64, (int) Math.ceil(sigma*3));
            float[] kernel = new float[2*r+1];
            float sum = 0;
            for (int k = -r; k <= r; k++) {
                kernel[k+r] = (float) Math.exp(-.5*k*k/(sigma*sigma));
                sum += kernel[k+r];
            }
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
                float a = 0, red = 0, green = 0, blue = 0;
                for (int k = -r; k <= r; k++) {
                    int ix = axis == 0 ? x+k : x, iy = axis == 0 ? y : y+k;
                    if (ix < 0 || iy < 0 || ix >= w || iy >= h) continue;
                    int c = in[iy*w+ix];
                    float f = kernel[k+r] * Color.alpha(c);
                    a += f;
                    red += f*Color.red(c);
                    green += f*Color.green(c);
                    blue += f*Color.blue(c);
                }
                out[y*w+x] = a <= 0 ? 0 : Color.argb(byteValue(a/sum), byteValue(red/a),
                        byteValue(green/a), byteValue(blue/a));
            }
            int[] temp = in;
            in = out;
            out = temp;
        }
        return bitmap(src, in);
    }

    private static Bitmap shadow(Bitmap src, float dx, float dy, float radius, int ink) {
        Bitmap shade = shift(gaussian(monochrome(src, ink), radius, radius), dx, dy);
        return stack(shade, src, BlendMode.SRC_OVER);
    }

    private static float[] list(String values) {
        String[] items = values.trim().split("[,\\s]+");
        float[] result = new float[items.length];
        for (int i = 0; i < items.length; i++) result[i] = number(items[i]);
        return result;
    }

    static Bitmap filter(Bitmap source, String filter, Svg.Node graph, RectF rect, float scale) {
        Matcher css = CSS.matcher(filter);
        Bitmap out = source;
        while (css.find()) {
            String op = css.group(1), args = css.group(2);
            if (op.equals("url")) {
                if (graph != null) out = pipeline(out, graph, rect, scale);
            } else if (op.equals("blur")) {
                float radius = number(args)*scale;
                out = gaussian(out, radius, radius);
            } else if (op.equals("drop-shadow")) {
                String[] parts = args.split("\\s+", 4);
                if (parts.length == 4) out = shadow(out, number(parts[0])*scale, number(parts[1])*scale,
                        number(parts[2])*scale, Svg.color(parts[3]));
            } else out = color(out, new ColorMatrixColorFilter(matrix(op, number(args.replace("deg", "")))));
        }
        return out;
    }

    private static Bitmap pipeline(Bitmap src, Svg.Node graph, RectF box, float scale) {
        HashMap<String, Bitmap> images = new HashMap<>();
        images.put("SourceGraphic", src);
        images.put("SourceAlpha", monochrome(src, Color.BLACK));
        Bitmap out = src;
        for (Svg.Node filter : graph.children) {
            Bitmap a = images.getOrDefault(filter.get("in"), out);
            Bitmap b = images.getOrDefault(filter.get("in2"), src);
            float dx = filter.num("dx", 0)*scale, dy = filter.num("dy", 0)*scale;
            float[] sigma = list(filter.get("stdDeviation", "0"));
            int ink = Svg.alpha(Svg.color(filter.get("flood-color", "#000000")), filter.num("flood-opacity", 1));
            switch (filter.tag) {
                case "feGaussianBlur":
                    out = gaussian(a, sigma[0]*scale, sigma[sigma.length-1]*scale);
                    break;
                case "feDropShadow": out = shadow(a, dx, dy, sigma[0]*scale, ink); break;
                case "feOffset": out = shift(a, dx, dy); break;
                case "feFlood":
                    out = blank(a);
                    out.eraseColor(ink);
                    break;
                case "feMerge":
                    out = blank(a);
                    for (Svg.Node entry : filter.children)
                        out = stack(out, images.getOrDefault(entry.get("in"), src), BlendMode.SRC_OVER);
                    break;
                case "feColorMatrix":
                    out = color(a, new ColorMatrixColorFilter(matrix(filter.get("type"), filter.num("values", 0))));
                    break;
                case "feComposite":
                    if (filter.get("operator").equals("arithmetic")) {
                        int[] left = pixels(a), right = pixels(b);
                        float k2 = filter.num("k2", 0), k3 = filter.num("k3", 0);
                        for (int i = 0; i < left.length; i++) {
                            int c = left[i], d = right[i];
                            left[i] = Color.argb(byteValue(k2*Color.alpha(c)+k3*Color.alpha(d)),
                                    byteValue(k2*Color.red(c)+k3*Color.red(d)),
                                    byteValue(k2*Color.green(c)+k3*Color.green(d)),
                                    byteValue(k2*Color.blue(c)+k3*Color.blue(d)));
                        }
                        out = bitmap(a, left);
                    } else out = stack(b, a, BlendMode.SRC_IN);
                    break;
                case "feBlend": out = stack(b, a, blend(filter.get("mode"))); break;
                case "feTile": out = a; break;
                default: out = sample(filter, a, b, scale);
            }
            if (filter.attrs.containsKey("result")) images.put(filter.get("result"), out);
        }
        // Limit the result inside the authored filter region.
        float x = box.left + fraction(graph.get("x", "-10%"))*box.width();
        float y = box.top + fraction(graph.get("y", "-10%"))*box.height();
        float w = fraction(graph.get("width", "120%"))*box.width();
        float h = fraction(graph.get("height", "120%"))*box.height();
        Bitmap clipped = blank(src);
        Canvas c = new Canvas(clipped);
        c.clipRect(x, y, x+w, y+h);
        c.drawBitmap(out, 0, 0, null);
        return clipped;
    }

    private static float fraction(String s) {
        return s.endsWith("%") ? number(s.substring(0, s.length()-1))/100 : number(s);
    }

    private static int pixel(int[] src, int w, int h, int x, int y) {
        return src[clamp(y, 0, h-1)*w+clamp(x, 0, w-1)];
    }

    // Seeded lattice noise for the two small turbulence examples. Host
    // interpolation and the noise permutation can differ from browsers.
    private static float lattice(int x, int y, int seed) {
        int n = x*37199 + y*103483 + seed*73939133;
        n = (n ^ (n >>> 13)) * 60493;
        return (n & 65535) / 65535f;
    }

    private static float noise(float x, float y, int seed) {
        int a = (int) Math.floor(x), b = (int) Math.floor(y);
        float fx = x-a, fy = y-b;
        fx *= fx*(3-2*fx);
        fy *= fy*(3-2*fy);
        float p = (1-fx)*lattice(a,b,seed)+fx*lattice(a+1,b,seed);
        float q = (1-fx)*lattice(a,b+1,seed)+fx*lattice(a+1,b+1,seed);
        return p*(1-fy)+q*fy;
    }

    private static int transfer(Svg.Node func, float t) {
        switch (func.get("type")) {
            case "discrete":
            case "table":
                float[] values = list(func.get("tableValues"));
                if (func.get("type").equals("discrete"))
                    t = values[Math.min(values.length-1, (int) (t*values.length))];
                else {
                    float f = t*(values.length-1);
                    int i = (int) f;
                    t = values[i] + (values[Math.min(i+1, values.length-1)]-values[i])*(f-i);
                }
                break;
            case "gamma":
                t = (float) (func.num("amplitude", 1)*Math.pow(t, func.num("exponent", 1))+func.num("offset", 0));
                break;
            case "linear": t = func.num("slope", 1)*t+func.num("intercept", 0); break;
        }
        return byteValue(t*255);
    }

    private static Bitmap sample(Svg.Node op, Bitmap a, Bitmap b, float scale) {
        int w = a.getWidth(), h = a.getHeight();
        int[] in = pixels(a), out = new int[w*h];
        int[] other = op.tag.equals("feDisplacementMap") ? pixels(b) : null;
        float[] radius = list(op.get("radius", "0")), kernel = list(op.get("kernelMatrix", "0"));
        int rx = clamp(Math.round(radius[0]*scale), 1, 16);
        int ry = clamp(Math.round(radius[radius.length-1]*scale), 1, 16);
        int[][] lut = new int[4][256];
        for (int i = 0; i < 4; i++) for (int c = 0; c < 256; c++) lut[i][c] = c;
        if (op.tag.equals("feComponentTransfer")) {
            for (Svg.Node f : op.children) {
                int channel = "BGRA".indexOf(f.tag.charAt(f.tag.length()-1));
                if (channel >= 0) for (int i = 0; i < 256; i++) lut[channel][i] = transfer(f, i/255f);
            }
        }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            int i = y*w+x, p = in[i];
            switch (op.tag) {
                case "feComponentTransfer":
                    out[i] = Color.argb(lut[3][Color.alpha(p)], lut[2][Color.red(p)],
                            lut[1][Color.green(p)], lut[0][Color.blue(p)]);
                    break;
                case "feMorphology":
                    boolean dilate = op.get("operator").equals("dilate");
                    for (int j = -ry; j <= ry; j++) for (int k = -rx; k <= rx; k++) {
                        int candidate = pixel(in, w, h, x+k, y+j);
                        if (dilate ? Color.alpha(candidate) > Color.alpha(p) :
                                Color.alpha(candidate) < Color.alpha(p)) p = candidate;
                    }
                    out[i] = p;
                    break;
                case "feTurbulence":
                    float f = op.num("baseFrequency", .1f) / scale;
                    int seed = (int) op.num("seed", 0);
                    int octaves = clamp((int) op.num("numOctaves", 1), 1, 8);
                    int result = 0;
                    for (int channel = 0; channel < 4; channel++) {
                        float amount = 0;
                        for (int o = 0; o < octaves; o++) {
                            int factor = 1 << o;
                            float v = noise(x*f*factor, y*f*factor, seed+channel*47+o);
                            amount += (op.get("type").equals("fractalNoise") ? v-.5f : Math.abs(2*v-1))/factor;
                        }
                        if (op.get("type").equals("fractalNoise")) amount += .5f;
                        result |= byteValue(amount*255) << (8*channel);
                    }
                    out[i] = result;
                    break;
                case "feDisplacementMap":
                    float size = op.num("scale", 0)*scale;
                    int dx = Math.round((Color.red(other[i])/255f-.5f)*size);
                    int dy = Math.round((Color.green(other[i])/255f-.5f)*size);
                    out[i] = pixel(in, w, h, x+dx, y+dy);
                    break;
                case "feConvolveMatrix":
                    int stride = Math.max(1, Math.round(scale));
                    for (int channel = 0; channel < 4; channel++) {
                        float sum = 0;
                        for (int k = 0; k < Math.min(9, kernel.length); k++) {
                            int q = pixel(in, w, h, x+(1-k%3)*stride, y+(1-k/3)*stride);
                            sum += ((q >>> (8*channel)) & 255)*kernel[k];
                        }
                        out[i] |= byteValue(sum) << (8*channel);
                    }
                    break;
                case "feDiffuseLighting":
                case "feSpecularLighting":
                    if (!op.children.isEmpty()) out[i] = light(op, in, w, h, x, y, scale);
                    break;
                default: out[i] = p;
            }
        }
        return bitmap(a, out);
    }

    private static int light(Svg.Node op, int[] in, int w, int h, int x, int y, float scale) {
        Svg.Node lamp = op.children.get(0);
        double slope = op.num("surfaceScale", 1)*scale/510;
        double nx = slope*(Color.alpha(pixel(in,w,h,x-1,y))-Color.alpha(pixel(in,w,h,x+1,y)));
        double ny = slope*(Color.alpha(pixel(in,w,h,x,y-1))-Color.alpha(pixel(in,w,h,x,y+1)));
        double length = Math.sqrt(nx*nx + ny*ny + 1);
        double lx, ly, lz;
        if (lamp.tag.equals("feDistantLight")) {
            double az = Math.toRadians(lamp.num("azimuth", 0)), el = Math.toRadians(lamp.num("elevation", 0));
            lx = Math.cos(az)*Math.cos(el);
            ly = Math.sin(az)*Math.cos(el);
            lz = Math.sin(el);
        } else {
            lx = lamp.num("x", 0)*scale-x;
            ly = lamp.num("y", 0)*scale-y;
            lz = lamp.num("z", 0)*scale;
        }
        boolean specular = op.tag.equals("feSpecularLighting");
        if (specular) lz += Math.sqrt(lx*lx+ly*ly+lz*lz);
        double amount = Math.max(0, (nx*lx+ny*ly+lz) / Math.max(.001, length*Math.sqrt(lx*lx+ly*ly+lz*lz)));
        float intensity = specular ? (float) (op.num("specularConstant", 1)*Math.pow(amount,
                op.num("specularExponent", 1))) : (float) amount*op.num("diffuseConstant", 1);
        int ink = Svg.color(op.get("lighting-color", "#ffffff"));
        return Color.rgb(byteValue(Color.red(ink)*intensity), byteValue(Color.green(ink)*intensity),
                byteValue(Color.blue(ink)*intensity));
    }
}
