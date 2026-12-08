package com.example.dualicontransparent;

import android.graphics.Color;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.Drawable;
import android.graphics.drawable.LayerDrawable;

/**
 * Turns only the XSpace badge transparent while keeping the real app artwork.
 */
final class BadgeUtils {

    private BadgeUtils() {
    }

    static Drawable transparentize(Drawable base, Drawable badged) {
        if (base == null) return badged;
        if (badged == null || badged == base) return base;

        // LayerDrawable: MIUI stacks the badge on top of the original icon.
        // Replace every layer after the first with a transparent drawable of
        // the same bounds/id so layout and hit areas stay untouched.
        if (badged instanceof LayerDrawable) {
            LayerDrawable layers = (LayerDrawable) badged;
            int count = layers.getNumberOfLayers();
            if (count > 1) {
                Drawable[] out = new Drawable[count];
                for (int i = 0; i < count; i++) {
                    Drawable layer = layers.getDrawable(i);
                    if (i == 0 && layer != null) {
                        out[i] = layer;
                    } else {
                        ColorDrawable clear = new ColorDrawable(Color.TRANSPARENT);
                        if (layer != null) clear.setBounds(layer.getBounds());
                        out[i] = clear;
                    }
                }
                LayerDrawable result = new LayerDrawable(out);
                for (int i = 0; i < count; i++) {
                    try {
                        result.setId(i, layers.getId(i));
                    } catch (Throwable ignored) {
                        // Layer ids are cosmetic for this use case.
                    }
                }
                result.setBounds(badged.getBounds());
                return result;
            }
        }

        // BitmapDrawable / pre-baked artwork: the badge is merged into the
        // pixels, so the only safe way to remove it is to use the base icon.
        return base;
    }
}
