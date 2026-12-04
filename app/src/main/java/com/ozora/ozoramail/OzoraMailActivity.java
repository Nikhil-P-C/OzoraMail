package com.ozora.ozoramail;

import org.libsdl.app.SDLActivity;

/**
 * Ozora Mail has no Java UI: everything (inbox, reader, compose, settings) is drawn by the C++ Ozora 2D framework.
 * This activity only hosts the SDL surface and loads the native libraries (libSDL3.so + libmain.so).
 */
public class OzoraMailActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[]{"SDL3", "main"};
    }
}
