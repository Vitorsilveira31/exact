package android.database;

import java.util.ArrayList;

public class MatrixCursor implements Cursor {
    public final String[] columns;
    public final ArrayList<Object> values = new ArrayList<>();
    public int count;
    public MatrixCursor(String[] columns) { this.columns = columns; }
    public void addRow(Iterable<?> row) {
        count++;
        row.forEach(values::add);
    }
}
