package dev.exact.c23;

import android.app.Activity;
import android.content.Intent;
import android.widget.Toast;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import org.json.JSONException;
import org.json.JSONObject;

final class DocumentSave {
    static final int SAVE = 4303;
    private final Main main;
    private String saving;

    DocumentSave(Main main) { this.main = main; }

    // An export presents Android's document picker. A cancelled picker
    // discards the in-memory snapshot and never opens an output stream.
    @SuppressWarnings("deprecation")
    boolean effect(String kind, JSONObject args) throws JSONException {
        if (!kind.equals("saveFile")) return false;
        String name = args.getString("suggestedName");
        if (saving != null || !name.matches("[A-Za-z0-9 ]+[.](md|json|m3u8|tsv)")) return true;
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                .setType(name.endsWith(".tsv") ? "text/tab-separated-values"
                        : name.endsWith(".md") ? "text/markdown" : name.endsWith(".m3u8")
                        ? "application/vnd.apple.mpegurl" : "application/json")
                .putExtra(Intent.EXTRA_TITLE, name);
        saving = args.getString("text");
        try { main.startActivityForResult(intent, SAVE); }
        catch (android.content.ActivityNotFoundException | SecurityException error) {
            saving = null;
            failedSave();
        }
        return true;
    }

    private void failedSave() {
        if (!main.isDestroyed()) Toast.makeText(main, "Could not save file.", Toast.LENGTH_SHORT).show();
    }

    void result(int requestCode, int resultCode, Intent data) {
        if (requestCode != SAVE) return;
        String text = saving;
        saving = null;
        if (resultCode != Activity.RESULT_OK || text == null || data == null || data.getData() == null
                || !"content".equals(data.getData().getScheme())) return;
        var target = data.getData();
        new Thread(() -> {
            try (var out = main.getContentResolver().openOutputStream(target, "wt")) {
                if (out == null) throw new IOException("Missing destination");
                out.write(text.getBytes(StandardCharsets.UTF_8));
            } catch (IOException | SecurityException | IllegalArgumentException error) {
                main.runOnUiThread(this::failedSave);
            }
        }, "Exact document export").start();
    }

}
