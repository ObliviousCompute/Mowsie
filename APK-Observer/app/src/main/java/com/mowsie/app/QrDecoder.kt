package com.mowsie.app

import com.google.zxing.BinaryBitmap
import com.google.zxing.DecodeHintType
import com.google.zxing.LuminanceSource
import com.google.zxing.ReaderException
import com.google.zxing.common.HybridBinarizer
import com.google.zxing.qrcode.QRCodeReader

/** Only QR is used. A reader belongs to one thread, never shared across camera and clipboard. */
internal class QrDecoder {
    private val reader = QRCodeReader()
    private val hints = mapOf(
        DecodeHintType.TRY_HARDER to true,
        DecodeHintType.CHARACTER_SET to "UTF-8"
    )

    fun decode(source: LuminanceSource): String? {
        for (variant in listOf(source, source.invert())) {
            try {
                return reader.decode(BinaryBitmap(HybridBinarizer(variant)), hints).text
            } catch (_: ReaderException) {
                // The app displays bright modules on dark glass. Try the opposite contrast.
            } finally {
                reader.reset()
            }
        }
        return null
    }
}
