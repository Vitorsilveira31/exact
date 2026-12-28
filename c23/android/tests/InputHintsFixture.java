package dev.exact.c23;

import android.text.method.PasswordTransformationMethod;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static android.text.InputType.*;
import static dev.exact.c23.Widgets.tap;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class InputHintsFixture {
    private static void masked(EditText field) {
        assertEquals(TYPE_CLASS_TEXT | TYPE_TEXT_VARIATION_PASSWORD | TYPE_TEXT_FLAG_NO_SUGGESTIONS,
                field.getInputType());
        assertTrue(field.getTransformationMethod() instanceof PasswordTransformationMethod);
        assertTrue((field.getImeOptions() & EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING) != 0);
        assertEquals(EditorInfo.IME_ACTION_DONE, field.getImeOptions() & EditorInfo.IME_MASK_ACTION);
        // Android 15 can append passwordAuto after the explicit hint.
        assertEquals(View.AUTOFILL_HINT_PASSWORD, field.getAutofillHints()[0]);
    }

    @Test public void passwordTakesPriorityOverKeyboardHints() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            if ("password".equals(System.getProperty("contract"))) {
                EditText passphrase = root.findViewWithTag("passphrase");
                passphrase.setText("A.34");
                masked(passphrase);
                return;
            }
            EditText phone = root.findViewWithTag("phone");
            masked(phone);
            phone.setText("012345");
            phone.setSelection(1, 4);
            tap(root, "reveal");
            assertEquals(TYPE_CLASS_PHONE, phone.getInputType());
            assertEquals(View.IMPORTANT_FOR_AUTOFILL_AUTO, phone.getImportantForAutofill());
            assertTrue(phone.getAutofillHints() == null || phone.getAutofillHints().length == 0);
            assertFalse(phone.getTransformationMethod() instanceof PasswordTransformationMethod);
            assertEquals(0, phone.getImeOptions() & EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
            assertEquals("012345", phone.getText().toString());
            assertEquals(1, phone.getSelectionStart());
            assertEquals(4, phone.getSelectionEnd());
            tap(root, "reveal");
            masked(phone);
            assertEquals("012345", phone.getText().toString());
            assertEquals(1, phone.getSelectionStart());
            assertEquals(4, phone.getSelectionEnd());
            EditText price = root.findViewWithTag("price");
            EditText site = root.findViewWithTag("site");
            EditText count = root.findViewWithTag("count");
            assertEquals(TYPE_CLASS_NUMBER | TYPE_NUMBER_FLAG_DECIMAL, price.getInputType());
            assertEquals(TYPE_CLASS_TEXT | TYPE_TEXT_VARIATION_URI, site.getInputType());
            assertEquals(TYPE_CLASS_NUMBER, count.getInputType());
            EditText contact = root.findViewWithTag("contact");
            assertArrayEquals(new String[]{View.AUTOFILL_HINT_EMAIL_ADDRESS}, contact.getAutofillHints());
            assertTrue((contact.getInputType() & TYPE_TEXT_FLAG_NO_SUGGESTIONS) != 0);
            EditText otp = root.findViewWithTag("otp");
            assertArrayEquals(new String[]{"smsOTPCode"}, otp.getAutofillHints());
            EditText family = root.findViewWithTag("family");
            assertTrue(family.getAutofillHints() == null || family.getAutofillHints().length == 0);
            EditText address = root.findViewWithTag("address");
            assertArrayEquals(new String[]{View.AUTOFILL_HINT_POSTAL_ADDRESS}, address.getAutofillHints());
            assertEquals(EditorInfo.IME_ACTION_UNSPECIFIED, address.getImeOptions() & EditorInfo.IME_MASK_ACTION);
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
