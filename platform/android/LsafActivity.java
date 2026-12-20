package org.libsdl.app;

import android.content.Context;
import android.os.Bundle;
import android.text.Selection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputConnectionWrapper;
import android.widget.RelativeLayout;

public class LsafActivity extends SDLActivity {
    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout != null) {
            mTextEdit = new FieldEditor(this);
            mLayout.addView(mTextEdit, new RelativeLayout.LayoutParams(0, 0));
        }
    }

    private static class FieldEditor extends SDLDummyEdit {
        FieldEditor(Context context) {
            super(context);
        }

        @Override
        public InputConnection onCreateInputConnection(EditorInfo info) {
            SDLInputConnection connection = (SDLInputConnection) super.onCreateInputConnection(info);
            // Give the IME a deletable prefix without copying field contents into the editor.
            String offset = nativeGetHint("LSAF_ANDROID_CURSOR");
            int count = offset == null ? 0 : Integer.parseInt(offset);
            StringBuilder prefix = new StringBuilder(count);
            for (int i = 0; i < count; i++) prefix.append(' ');
            connection.getEditable().append(prefix);
            Selection.setSelection(connection.getEditable(), count);
            connection.mCommittedText = prefix.toString();
            info.initialSelStart = info.initialSelEnd = count;

            ic = new InputConnectionWrapper(connection, false) {
                @Override
                public boolean deleteSurroundingTextInCodePoints(int before, int after) {
                    if (before > 0 && after == 0) {
                        return connection.deleteSurroundingText(before, 0);
                    }
                    return super.deleteSurroundingTextInCodePoints(before, after);
                }
            };
            return ic;
        }
    }
}
