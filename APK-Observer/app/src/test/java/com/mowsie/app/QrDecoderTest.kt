package com.mowsie.app

import com.google.zxing.BarcodeFormat
import com.google.zxing.EncodeHintType
import com.google.zxing.PlanarYUVLuminanceSource
import com.google.zxing.RGBLuminanceSource
import com.google.zxing.qrcode.QRCodeWriter
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class QrDecoderTest {
    private val side=256
    private val decoder=QrDecoder()

    @Test fun cameraAndPasteBothContrasts(){
        for(type in listOf("Mowsie","Field","Worm")){
            val text="$type:Café🌱:"+"ab".repeat(32)
            val bits=QRCodeWriter().encode(text,BarcodeFormat.QR_CODE,side,side,
                mapOf(EncodeHintType.CHARACTER_SET to "UTF-8"))
            val rgb=IntArray(side*side){if(bits[it%side,it/side])0 else 0xffffff}
            val luma=ByteArray(rgb.size){rgb[it].toByte()}
            for(src in listOf(RGBLuminanceSource(side,side,rgb),
                PlanarYUVLuminanceSource(luma,side,side,0,0,side,side,false))){
                assertEquals(text,decoder.decode(src))
                assertEquals(text,decoder.decode(src.invert()))
            }
        }
    }

    @Test fun emptyFramesNeverReuseAnEarlierResult(){
        assertNull(decoder.decode(RGBLuminanceSource(side,side,IntArray(side*side))))
    }
}
