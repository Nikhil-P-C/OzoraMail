package com.ozora.ozoramail;

import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;

import org.libsdl.app.SDLActivity;

/**
 * Ozora Mail has no Java UI: everything (inbox, reader, compose, settings) is drawn by the C++ Ozora 2D framework.
 * This activity hosts the SDL surface, loads the native libraries (libSDL3.so + libmain.so) and gives the native code the
 * two things it cannot do itself: start / stop the background mail service, and draw emoji with the phone's own emoji font.
 */
public class OzoraMailActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[]{"SDL3", "main"};
    }

    /** Called from native code: start / stop the "watching for new mail" foreground service. */
    public void setMailService(boolean on) {
        Intent i = new Intent(this, MailService.class);
        try {
            if (on) startForegroundService(i); else stopService(i);
        } catch (RuntimeException e) {
            // starting a foreground service is refused while the app is not visible; it is retried the next time the app opens
        }
    }

    /**
     * Called from native code: draws `s` (emoji, possibly with joiners / flags / skin tones) at `px` pixels with the system
     * font and returns {width, height, ARGB pixels...}, or null when it cannot.
     */
    public int[] renderEmoji(String s, int px) {
        try {
            Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
            p.setTextSize(px);
            Paint.FontMetrics fm = p.getFontMetrics();
            int w = Math.max(1, (int) Math.ceil(p.measureText(s)) + 2);
            int h = Math.max(1, (int) Math.ceil(fm.descent - fm.ascent));
            if (w > 4096 || h > 4096) return null;
            Bitmap bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888);
            new Canvas(bmp).drawText(s, 1, -fm.ascent, p);
            int[] out = new int[2 + w * h];
            out[0] = w;
            out[1] = h;
            bmp.getPixels(out, 2, w, 0, 0, w, h);
            bmp.recycle();
            return out;
        } catch (Throwable t) {
            return null;
        }
    }
}
