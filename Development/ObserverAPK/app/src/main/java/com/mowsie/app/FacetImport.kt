package com.mowsie.app

import android.content.ClipData
import android.content.ContentResolver
import android.content.Intent
import android.graphics.BitmapFactory
import android.net.Uri
import androidx.core.content.IntentCompat
import com.google.zxing.RGBLuminanceSource
import java.io.ByteArrayOutputStream

/** Only public references. No URL fetching, paths, profile access or writes. */
internal class FacetImport private constructor(private val image:Uri?, private val text:String?) {
    companion object {
        fun picture(uri: Uri?) = uri?.takeIf {
            it.scheme==ContentResolver.SCHEME_CONTENT && !it.authority.isNullOrBlank()
        }?.let { FacetImport(it,null) }

        private fun typed(value:CharSequence?) = value?.takeIf { it.length in 1..1024 }
            ?.let { FacetImport(null,it.toString()) }

        fun clip(clip:ClipData?):FacetImport? {
            if(clip==null || clip.itemCount!=1 ||
                clip.description.extras?.getBoolean("android.content.extra.IS_SENSITIVE",false)==true ||
                clip.description.label?.toString()?.startsWith("Crumbs ")==true)return null
            val item=clip.getItemAt(0)
            return if(item.uri!=null)picture(item.uri) else typed(item.text)
        }

        fun shared(intent:Intent):FacetImport? {
            if(intent.action!=Intent.ACTION_SEND)return null
            val type=intent.type ?: return null
            return when {
                type.startsWith("image/") -> picture(
                    IntentCompat.getParcelableExtra(intent,Intent.EXTRA_STREAM,Uri::class.java)
                    ?: intent.clipData?.takeIf { it.itemCount==1 }?.getItemAt(0)?.uri)
                type=="text/plain" -> typed(intent.getCharSequenceExtra(Intent.EXTRA_TEXT))
                else -> null
            }
        }
    }

    // Call on the image worker. Even a small compressed image may expand enormously.
    fun read(resolver:ContentResolver):ScanIdentity? {
        if(text!=null)return ScanProtocol.Recognize(text)
        val bytes=resolver.openInputStream(image ?: return null)?.use { stream ->
            val out=ByteArrayOutputStream()
            val buffer=ByteArray(16384)
            while(true) {
                val count=stream.read(buffer)
                if(count<0)break
                if(count==0 || out.size()+count>8_000_000)return null
                out.write(buffer,0,count)
            }
            out.toByteArray()
        } ?: return null
        val bounds=BitmapFactory.Options().apply { inJustDecodeBounds=true }
        BitmapFactory.decodeByteArray(bytes,0,bytes.size,bounds)
        if(bounds.outWidth<=0 || bounds.outHeight<=0)return null
        var scale=1
        while(maxOf(bounds.outWidth,bounds.outHeight)/scale>1600)scale*=2
        val bitmap=BitmapFactory.decodeByteArray(bytes,0,bytes.size,
            BitmapFactory.Options().apply { inSampleSize=scale }) ?: return null
        try {
            if(bitmap.width>1601 || bitmap.height>1601)return null
            val pixels=IntArray(bitmap.width*bitmap.height)
            bitmap.getPixels(pixels,0,bitmap.width,0,0,bitmap.width,bitmap.height)
            return QrDecoder().decode(RGBLuminanceSource(bitmap.width,bitmap.height,pixels))
                ?.let(ScanProtocol::Recognize)
        } finally { bitmap.recycle() }
    }
}
