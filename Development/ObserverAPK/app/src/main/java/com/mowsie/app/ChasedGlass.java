package com.mowsie.app;

import android.graphics.*;
import android.graphics.drawable.Drawable;

/** Only the glass and its rounded clip. ObserverEtching owns all ornament. */
final class ChasedGlass extends Drawable {
    final boolean header;
    final float unit;
    final Paint wash=new Paint(Paint.ANTI_ALIAS_FLAG), ripple=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    private final Path plate=new Path();
    private int opacity=255;
    private int backing;
    private Flux level=Flux.Normal;
    void flux(Flux value,boolean prismArt){
        // On Prism/QR the static artwork itself is the opaque base.
        // Never put a solid sheet in front of the preview or the code.
        level=value;
        if(header && !getBounds().isEmpty())onBoundsChange(getBounds());
        int alpha=prismArt || header ? 0 : value.glassAlpha(72);
        backing=(alpha<<24)|0x060e1c;
        invalidateSelf();
    }
    private ColorFilter filter;
    ChasedGlass(boolean header,int ignoredTint,float density,Bitmap skin){
        this.header=header;unit=density;
        BitmapShader shader=new BitmapShader(skin,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
        Matrix m=new Matrix(); m.setScale(.50f,.50f); shader.setLocalMatrix(m); ripple.setShader(shader);
        ripple.setAlpha(151);
    }
    @Override protected void onBoundsChange(Rect b){
        float w=b.width()/unit,h=b.height()/unit;
        plate.rewind();
        if(w<80||h<38)return;
        plate.addRoundRect(0,0,w,h,15,15,Path.Direction.CW);
        if(header)wash.setShader(FacetGlassKt.foregroundWash(w,h,level));
        else wash.setShader(new LinearGradient(0,0,w*.23f,h,
            new int[]{0x521f384e,0x29122f47,0x38132e43,0x6511273b},null,Shader.TileMode.CLAMP));
    }
    @Override public void getOutline(Outline outline){
        outline.setRoundRect(getBounds(),unit*15f);
        outline.setAlpha(0f);
    }
    @Override public void draw(Canvas c){
        int mark=c.save();c.translate(getBounds().left,getBounds().top);c.scale(unit,unit);
        if(opacity!=255)c.saveLayerAlpha(0,0,getBounds().width()/unit,getBounds().height()/unit,opacity);
        c.clipPath(plate);
        if(backing!=0)c.drawColor(backing);
        c.drawPaint(wash);if(!header)c.drawPaint(ripple);
        c.restoreToCount(mark);
    }
    @Override public int getAlpha(){return opacity;}
    @Override public void setAlpha(int a){
        if(a!=opacity){opacity=a;invalidateSelf();}
    }
    @Override public ColorFilter getColorFilter(){return filter;}
    @Override public void setColorFilter(ColorFilter f){
        if(f==filter)return;
        filter=f;
        wash.setColorFilter(f);ripple.setColorFilter(f);
        invalidateSelf();
    }
    public int getOpacity(){return PixelFormat.TRANSLUCENT;}
}
