package org.lineageos.aperture.utils

import android.graphics.Bitmap

object ForwardRaw {
    init { System.loadLibrary("b4f") }
    external fun decode(path: String): Bitmap
}
