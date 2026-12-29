package org.libsdl.app;

public class ImeDeletionTest {
    private static void check(String text, int before, boolean points, String left, int keys) {
        int start = ImeDeletion.start(text, text.length(), before, points);
        if (!text.substring(0, start).equals(left) ||
            ImeDeletion.backspaces(text, start, text.length()) != keys)
            throw new AssertionError(text + " at " + start);
    }

    public static void main(String[] args) {
        check("ABC😀", 2, false, "ABC", 1);
        check("ABC😀", 1, true, "ABC", 1);
        check("ABC😀", 1, false, "ABC😀", 0);
        check("ABC😀", 2, true, "AB", 2);
        check("ABC😀!", 3, false, "ABC", 2);
        check("ABC\uD800", 1, true, "ABC\uD800", 0);
        check("Việt", 2, false, "Vi", 2);
        check("Xe\u0301", 2, true, "X", 1);
        check("    ", Integer.MAX_VALUE, false, "", 4);
        check("", 1, true, "", 0);
        System.out.println("Android IME deletion checks passed");
    }
}
