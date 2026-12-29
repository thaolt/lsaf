package org.libsdl.app;

import java.text.BreakIterator;
import java.util.Locale;

/** Translate an Android backward deletion into a UTF-16 range and SDL key presses. */
final class ImeDeletion {
    private ImeDeletion() {}

    static int start(CharSequence text, int end, int before, boolean codePoints) {
        if (end <= 0 || end > text.length() || before <= 0) return end;
        int start = end;
        while (before > 0 && start > 0) {
            int cp = Character.codePointBefore(text, start);
            // Neither split a pair nor send an extra Backspace for its second unit.
            if (cp >= Character.MIN_SURROGATE && cp <= Character.MAX_SURROGATE) return end;
            int units = Character.charCount(cp);
            if (!codePoints && before < units) return end;
            start -= units;
            before -= codePoints ? 1 : units;
        }
        return start;
    }

    static int backspaces(CharSequence text, int start, int end) {
        if (start >= end) return 0;
        if (end - start == 1) return 1;
        // LSAF deletes a grapheme per Backspace, including decomposed accents.
        BreakIterator chars = BreakIterator.getCharacterInstance(Locale.ROOT);
        chars.setText(text.subSequence(start, end).toString());
        int count = 0;
        while (chars.next() != BreakIterator.DONE) count++;
        return count;
    }
}
