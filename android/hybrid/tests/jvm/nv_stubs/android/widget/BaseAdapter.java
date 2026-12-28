package android.widget;

import android.database.DataSetObserver;
import android.view.View;
import android.view.ViewGroup;

public abstract class BaseAdapter implements ListAdapter, SpinnerAdapter {
    @Override public boolean hasStableIds() { return false; }
    @Override public void registerDataSetObserver(DataSetObserver observer) {}
    @Override public void unregisterDataSetObserver(DataSetObserver observer) {}
    @Override public boolean areAllItemsEnabled() { return true; }
    @Override public boolean isEnabled(int position) { return true; }
    @Override public View getDropDownView(int position, View recycled, ViewGroup parent) { return getView(position, recycled, parent); }
    @Override public int getItemViewType(int position) { return 0; }
    @Override public int getViewTypeCount() { return 1; }
    @Override public boolean isEmpty() { return getCount() == 0; }
}
