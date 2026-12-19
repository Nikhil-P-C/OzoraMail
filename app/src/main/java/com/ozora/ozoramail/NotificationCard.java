package com.ozora.ozoramail;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.text.TextPaint;
import android.text.TextUtils;

import java.util.Locale;

/**
 * Draws the notification body in the app's own menu style: dark navy panel, thin bright border and left edge, glowing diamond,
 * letter-spaced pixel-font label and sender with the hard drop shadow, Inter for the subject. The result is shown in an
 * ImageView, because a notification cannot carry custom fonts. Layout is in "units" (a 330 x 64 panel) scaled to the bitmap.
 */
final class NotificationCard {
    private static final float W = 330f, H = 64f;
    private static final int PX_W = 1000;
    private static Typeface pixel, body;

    private NotificationCard() {}

    private static void fonts(Context c) {
        if (pixel != null) return;
        try { pixel = Typeface.createFromAsset(c.getAssets(), "Fonts/Pixel Game.otf"); } catch (Throwable t) { pixel = Typeface.DEFAULT_BOLD; }
        try { body = Typeface.createFromAsset(c.getAssets(), "Fonts/Inter-Regular.otf"); } catch (Throwable t) { body = Typeface.DEFAULT; }
    }

    static Bitmap render(Context c, String label, String sender, String subject) {
        fonts(c);
        final float k = PX_W / W;
        final Bitmap bmp = Bitmap.createBitmap(PX_W, Math.round(H * k), Bitmap.Config.ARGB_8888);
        final Canvas cv = new Canvas(bmp);
        cv.scale(k, k);

        final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setShader(new LinearGradient(0, 0, 0, H, 0xFF0B1B48, 0xFF050D2A, Shader.TileMode.CLAMP));
        cv.drawRect(0, 0, W, H, p);                                                        // panel
        p.setShader(new RadialGradient(24, H / 2, 70, 0x602F6FD6, 0x002F6FD6, Shader.TileMode.CLAMP));
        cv.drawRect(0, 0, W, H, p);                                                        // glow around the diamond
        p.setShader(null);

        p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(1.1f); p.setColor(0x8CBFD8FF);
        cv.drawRect(0.6f, 0.6f, W - 0.6f, H - 0.6f, p);                                    // thin bright border
        p.setStyle(Paint.Style.FILL); p.setColor(0xE6BFD8FF);
        cv.drawRect(0, 0, 3, H, p);                                                        // bright left edge, like a selected row

        final Path d = new Path();                                                         // the menu's diamond marker
        d.moveTo(24, H / 2 - 6); d.lineTo(30, H / 2); d.lineTo(24, H / 2 + 6); d.lineTo(18, H / 2); d.close();
        p.setColor(0xFFDCE9FF); cv.drawPath(d, p);

        final float x = 42, maxW = W - x - 14;
        final TextPaint t = new TextPaint(Paint.ANTI_ALIAS_FLAG);

        t.setTypeface(pixel); t.setTextSize(8.5f); t.setLetterSpacing(0.22f); t.setColor(0xFF7FB0FF);
        cv.drawText(TextUtils.ellipsize(label.toUpperCase(Locale.ROOT), t, maxW, TextUtils.TruncateAt.END).toString(), x, 19, t);

        t.setTextSize(13f); t.setLetterSpacing(0.08f); t.setColor(0xFFDCE9FF); t.setShadowLayer(0.01f, 1.2f, 1.6f, 0xC0000000);
        cv.drawText(TextUtils.ellipsize(sender.toUpperCase(Locale.ROOT), t, maxW, TextUtils.TruncateAt.END).toString(), x, 37, t);

        t.setShadowLayer(0, 0, 0, 0); t.setTypeface(body); t.setTextSize(11.5f); t.setLetterSpacing(0f); t.setColor(0xC7DCE9FF);
        cv.drawText(TextUtils.ellipsize(subject, t, maxW, TextUtils.TruncateAt.END).toString(), x, 55, t);   // emoji fall back to the system font
        return bmp;
    }
}
