// SPDX-License-Identifier: Apache-2.0

package org.lineageos.aperture.utils

import android.content.ContentResolver
import android.content.ContentValues
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.location.Location
import android.net.Uri
import android.os.Build
import android.os.SystemClock
import android.provider.MediaStore
import android.util.Log
import androidx.annotation.RequiresApi
import androidx.exifinterface.media.ExifInterface
import java.io.File

@RequiresApi(Build.VERSION_CODES.Q)
object UnprocessedPhotoProcessor {
    // Match unprocess: let the platform decode the DNG, without additional filters.
    fun save(resolver: ContentResolver, dng: File, timestamp: Long, location: Location?, forward: Boolean): Uri {
        val start = SystemClock.elapsedRealtime()
        val orientation = ExifInterface(dng).getAttribute(ExifInterface.TAG_ORIENTATION)
        val values = ContentValues().apply {
            put(MediaStore.Images.Media.DISPLAY_NAME, StorageUtils.getTimeString(timestamp) + ".jpg")
            put(MediaStore.Images.Media.MIME_TYPE, "image/jpeg")
            put(MediaStore.Images.Media.DATE_TAKEN, timestamp)
            put(MediaStore.Images.Media.RELATIVE_PATH, StorageUtils.STORAGE_DESTINATION)
            put(MediaStore.Images.Media.IS_PENDING, 1)
        }
        val uri = checkNotNull(resolver.insert(MediaStore.Images.Media.EXTERNAL_CONTENT_URI, values))
        var published = false
        try {
            val bitmap = if (forward) ForwardRaw.decode(dng.absolutePath) else checkNotNull(BitmapFactory.decodeFile(dng.absolutePath)) {
                "Platform could not decode DNG"
            }
            val size = "${bitmap.width}x${bitmap.height}"
            try {
                checkNotNull(resolver.openOutputStream(uri)).use {
                    check(bitmap.compress(Bitmap.CompressFormat.JPEG, 100, it))
                }
            } finally {
                bitmap.recycle()
            }
            checkNotNull(resolver.openFileDescriptor(uri, "rw")).use {
                ExifInterface(it.fileDescriptor).apply {
                    orientation?.let { value -> setAttribute(ExifInterface.TAG_ORIENTATION, value) }
                    location?.let { gps -> setGpsInfo(gps) }
                    saveAttributes()
                }
            }
            values.clear()
            values.put(MediaStore.Images.Media.IS_PENDING, 0)
            check(resolver.update(uri, values, null, null) == 1)
            published = true
            Log.i(if (forward) "B4F" else "Unprocessed", "DNG -> JPEG $size in ${SystemClock.elapsedRealtime() - start} ms")
            return uri
        } finally {
            if (!published) resolver.delete(uri, null, null)
        }
    }
}
