package dev.exact.c23;

import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.LinearLayout;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

/** Original product, collection, search, detail and cart routes with the bundled catalog. */
final class ShopFixture {
    private static Shop.Entry entry(View v) {
        if (v instanceof Shop.Entry) return (Shop.Entry)v;
        if (v instanceof ViewGroup) {
            ViewGroup group=(ViewGroup)v;
            for (int i=0;i<group.getChildCount();i++) {
                Shop.Entry item=entry(group.getChildAt(i));
                if (item!=null) return item;
            }
        }
        return null;
    }

    private static void arrange(View root) {
        resize(root,410,860);
        frames(2);
        resize(root,410,860);
    }

    private static void page(View root,String id,String expected) {
        Lists list=root.findViewWithTag(id);
        assertNotNull(id,list);
        int initial=list.rows.getHeight();
        assertTrue(id,initial>list.port.getHeight() && list.port.getHeight()>0);
        list.port.scrollTo(0,initial);
        arrange(root);
        assertTrue(id,list.rows.getHeight()>initial);
        list.port.scrollTo(0,initial+1);
        arrange(root);
        assertNotNull(expected,root.findViewWithTag(expected));
        list.port.scrollTo(0,0);
        arrange(root);
    }

    static void exercise(Main main,View root) {
        arrange(root);
        View tabs=root.findViewWithTag("tabs");
        assertEquals(root.getHeight(),tabs.getBottom());
        assertEquals(dp(root,49),tabs.getHeight());
        assertTrue(root.findViewWithTag("tab-home").isSelected());
        View first=root.findViewWithTag("best-seller-0");
        View second=root.findViewWithTag("best-seller-1");
        assertTrue(first.getWidth()>0 && second.getLeft()>first.getLeft());
        assertEquals(first.getTop(),second.getTop());
        tap(root,"featured-collection");
        arrange(root);
        page(root,"product-grid","product-card-24");
        tap(root,"sort-price-asc");
        arrange(root);
        assertNotNull(root.findViewWithTag("product-card-0"));
        tap(root,"back");
        assertNotNull(root.findViewWithTag("home-scroll"));
        tap(root,"tab-search");
        arrange(root);
        Shop.Entry item=entry(root);
        assertNotNull(item);
        assertEquals("Enter item code",item.field.getHint().toString());
        item.field.setText("  jkt-12  ");
        assertEquals("",label(root,"search-input"));
        item.field.onEditorAction(EditorInfo.IME_ACTION_SEARCH);
        assertEquals("JKT-12",label(root,"search-input"));
        frames(32);
        arrange(root);
        assertNotNull(root.findViewWithTag("search-count"));
        tap(root,"search-result-0");
        arrange(root);
        assertEquals("Hearthline Jacket",label(root,"product-title"));
        assertNull(root.findViewWithTag("tabs"));
        assertEquals("$123.58",label(root,"product-price"));
        Shared.Tray tray=root.findViewWithTag("product-carousel");
        assertTrue(tray.getWidth()>0);
        assertEquals(tray.getWidth()*4/3,tray.getHeight());
        LinearLayout gallery=(LinearLayout)tray.content.getChildAt(0);
        assertEquals(3*tray.getWidth(),gallery.getWidth());
        assertEquals("Hearthline Jacket, image 2 of 3",gallery.getChildAt(1).getContentDescription());
        tray.scrollTo(tray.getWidth(),0);
        arrange(root);
        assertEquals(tray.getWidth(),tray.getScrollX());
        tap(root,"option-Finish-Slate");
        assertEquals("Slate",label(root,"option-label-Finish"));
        tap(root,"add-to-cart");
        arrange(root);
        assertTrue(root.findViewWithTag("tab-cart").isSelected());
        assertNotNull(root.findViewWithTag("cart-badge"));
        assertEquals("1",label(root,"qty-0"));
        assertEquals("$123.58",label(root,"cart-subtotal"));
        tap(root,"qty-inc-0");
        assertEquals("2",label(root,"qty-0"));
        assertEquals("$247.16",label(root,"cart-subtotal"));
        ShadowActivity host=Shadow.extract(main);
        View checkout=root.findViewWithTag("checkout");
        assertFalse(checkout.isEnabled());
        assertFalse(checkout.performClick());
        assertNull(host.getNextStartedActivity());
        tap(root,"qty-dec-0");
        tap(root,"qty-dec-0");
        assertNotNull(root.findViewWithTag("cart-empty"));
        assertNull(root.findViewWithTag("cart-badge"));
        tap(root,"tab-search");
        if (root.findViewWithTag("product-title")!=null) tap(root,"back");
        EditText box=root.findViewWithTag("search-input");
        box.setText("Jacket");
        frames(32);
        arrange(root);
        page(root,"search-results","search-result-24");
        box.setText("");
        arrange(root);
        item.field.setText(" jkt-12 ");
        assertTrue(item.getChildAt(1).performClick());
        assertEquals("JKT-12",label(root,"search-input"));
    }
}
