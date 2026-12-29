package org.libsdl.app;

import android.content.Context;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.view.WindowInsets;
import android.text.Editable;
import android.text.Selection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputConnectionWrapper;
import android.view.inputmethod.InputMethodManager;
import android.widget.RelativeLayout;

public class LsafActivity extends SDLActivity {
    private static final int CARET_BOTTOM = 0x8001; // src/sdl_ime.c, SDL window pixels
    private static final int FIELD_TOP = 0x8002;
    private static final int FIELD_BOTTOM = 0x8003;
    private static final int IME_RESTART = 0x8004;
    private int fieldTop, fieldBottom, caretBottom;
    private final int[] origin = new int[2];
    private final Rect visible = new Rect();

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (mLayout != null) {
            mTextEdit = new FieldEditor(this);
            mLayout.addView(mTextEdit, new RelativeLayout.LayoutParams(0, 0));
            mLayout.setOnApplyWindowInsetsListener((view, insets) -> {
                updatePan(insets);
                return insets; // SDLSurface also tracks keyboard and system bars.
            });
            mLayout.getViewTreeObserver().addOnGlobalLayoutListener(
                    () -> updatePan(mLayout == null ? null : mLayout.getRootWindowInsets()));
        }
    }

    @Override
    protected boolean onUnhandledMessage(int command, Object param) {
        switch (command) {
            case FIELD_TOP: fieldTop = (Integer) param; return true;
            case FIELD_BOTTOM: fieldBottom = (Integer) param; return true;
            case IME_RESTART: restartInput(); return true;
            case CARET_BOTTOM: caretBottom = (Integer) param; break;
            default: return super.onUnhandledMessage(command, param);
        }
        if (mLayout != null) updatePan(mLayout.getRootWindowInsets());
        return true;
    }

    private void restartInput() {
        InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
        if (imm != null && mTextEdit != null) imm.restartInput(mTextEdit);
    }

    private void updatePan(WindowInsets insets) {
        if (mLayout == null) return;
        int shift = 0;
        if (caretBottom > 0 && insets != null) {
            int keyboardTop, safeTop;
            if (Build.VERSION.SDK_INT >= 30) {
                int height = insets.getInsets(WindowInsets.Type.ime()).bottom;
                keyboardTop = height == 0 ? Integer.MAX_VALUE : mLayout.getRootView().getHeight() - height;
                safeTop = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout()).top;
                mLayout.getLocationInWindow(origin);
            } else {
                mLayout.getWindowVisibleDisplayFrame(visible);
                keyboardTop = visible.bottom;
                safeTop = visible.top;
                mLayout.getLocationOnScreen(origin);
            }
            // Undo our previous translation before computing the absolute offset.
            int top = origin[1] - Math.round(mLayout.getTranslationY());
            int margin = Math.round(12 * getResources().getDisplayMetrics().density);
            if (keyboardTop < top + mLayout.getHeight()) {
                // Keep all lines tappable. Reduce the margin before giving up on
                // fitting the field. Taller editors retain LVGL's own scrolling.
                int roomAbove = top + fieldTop - safeTop;
                int overlap = top + fieldBottom - keyboardTop;
                if (roomAbove >= 0 && overlap <= roomAbove && caretBottom <= fieldBottom)
                    shift = Math.max(0, Math.min(overlap + margin, roomAbove));
                else
                    shift = Math.max(0, top + caretBottom + margin - keyboardTop);
            }
        }
        // Translate the view hierarchy so touch coordinates follow the surface.
        mLayout.setTranslationY(-shift);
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
                public boolean deleteSurroundingText(int before, int after) {
                    if (before > 0 && after == 0) return deletePrefix(connection, before, false);
                    return super.deleteSurroundingText(before, after);
                }

                @Override
                public boolean deleteSurroundingTextInCodePoints(int before, int after) {
                    if (before > 0 && after == 0) return deletePrefix(connection, before, true);
                    return super.deleteSurroundingTextInCodePoints(before, after);
                }
            };
            return ic;
        }

        /* SDL only sends the backspaces, so drop the same text from the IME's copy. */
        private static boolean deletePrefix(SDLInputConnection connection, int before, boolean codePoints) {
            Editable content = connection.getEditable();
            int end = Math.min(Selection.getSelectionStart(content), Selection.getSelectionEnd(content));
            int start = ImeDeletion.start(content, end, before, codePoints);
            int keys = ImeDeletion.backspaces(content, start, end);
            if (keys == 0) return true;
            content.delete(start, end);
            connection.mCommittedText = content.toString();
            return connection.deleteSurroundingText(keys, 0);
        }
    }
}
