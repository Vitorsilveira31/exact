package android.text;

public interface Editable extends CharSequence, GetChars, Spannable, Appendable {
    Editable replace(int start, int end, CharSequence source, int from, int to);
    Editable replace(int start, int end, CharSequence source);
    Editable insert(int at, CharSequence source, int from, int to);
    Editable insert(int at, CharSequence source);
    Editable delete(int start, int end);
    Editable append(CharSequence source);
    Editable append(CharSequence source, int from, int to);
    Editable append(char character);
    void clear();
    void clearSpans();
    void setFilters(InputFilter[] filters);
    InputFilter[] getFilters();

    class Factory {
        public Editable newEditable(CharSequence source) { throw new UnsupportedOperationException(); }
    }
}
