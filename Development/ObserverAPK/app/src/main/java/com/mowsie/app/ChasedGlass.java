package com.mowsie.app;

import android.graphics.*;
import android.graphics.drawable.Drawable;

/** One open-sided etching, reflected across the horizontal axis for the lower pane.
 * No full-perimeter stroke. Ripple and path geometry are static in pane coordinates. */
final class ChasedGlass extends Drawable {
    final boolean header,withEye;
    final float unit;
    final Paint wash=new Paint(Paint.ANTI_ALIAS_FLAG), ripple=new Paint(Paint.ANTI_ALIAS_FLAG|Paint.FILTER_BITMAP_FLAG);
    final Paint cavity=new Paint(Paint.ANTI_ALIAS_FLAG), catching=new Paint(Paint.ANTI_ALIAS_FLAG);
    final Paint glow=new Paint(Paint.ANTI_ALIAS_FLAG);
    final Path plate=new Path(), outside=new Path(), rail=new Path(), echo=new Path(),
          ornament=new Path(), fine=new Path(), stamp=new Path(), iris=new Path(), slit=new Path();
    private final int ink;
    private int opacity=255;
    private ColorFilter filter;
    float w,h;
    static int blend(int a,int b,float t){
        return Color.rgb((int)(Color.red(a)*(1-t)+Color.red(b)*t),
                         (int)(Color.green(a)*(1-t)+Color.green(b)*t),
                         (int)(Color.blue(a)*(1-t)+Color.blue(b)*t));
    }
    static int alpha(int color,int a){return (a<<24)|(color&0xffffff);}
    ChasedGlass(boolean header,boolean withEye,int tint,float density,Bitmap skin){
        this.header=header;this.withEye=withEye;unit=density;
        ink=blend(0xffadd9ee,tint,.38f);
        BitmapShader shader=new BitmapShader(skin,Shader.TileMode.REPEAT,Shader.TileMode.REPEAT);
        Matrix m=new Matrix(); m.setScale(.50f,.50f); shader.setLocalMatrix(m); ripple.setShader(shader);
        for(Paint p:new Paint[]{cavity,catching}){
            p.setStyle(Paint.Style.STROKE);p.setStrokeCap(Paint.Cap.ROUND);p.setStrokeJoin(Paint.Join.ROUND);
        }
        cavity.setColor(0xff000614); catching.setColor(ink);
        ripple.setAlpha(151);
    }
    void contour(Path p,float d,float end){
        float corner=15;
        p.moveTo(d,h-end);
        p.lineTo(d,corner);
        p.arcTo(d,d,2*corner-d,2*corner-d,180,90,false);
        p.lineTo(w-corner,d);
        p.arcTo(w-2*corner+d,d,w-d,2*corner-d,270,90,false);
        p.lineTo(w-d,h-end);
    }
    static void lozenge(Path p,float x,float y,float a,float b){
        p.moveTo(x-a,y);p.lineTo(x,y-b);p.lineTo(x+a,y);p.lineTo(x,y+b);p.close();
    }
    void corner(float x,float dir){
        // Small fan swept out of the corner, with an inset folded spear.
        ornament.moveTo(x+dir*7.35f,46); ornament.lineTo(x+dir*7.35f,20);
        ornament.cubicTo(x+dir*7.35f,11,x+dir*10.8f,10.8f,x+dir*12,12);
        ornament.cubicTo(x+dir*14.3f,14.3f,x+dir*7.6f,14.9f,x+dir*10.6f,9.6f);
        ornament.cubicTo(x+dir*12.7f,6.9f,x+dir*18,7.35f,x+dir*23,7.35f);
        ornament.lineTo(x+dir*53,7.35f);
        ornament.moveTo(x+dir*10.7f,14.8f);
        ornament.cubicTo(x+dir*12.1f,19,x+dir*9.5f,25,x+dir*7.35f,40);
        ornament.moveTo(x+dir*14.8f,10.7f);
        ornament.cubicTo(x+dir*20.9f,12.1f,x+dir*27,8.4f,x+dir*43,7.35f);
        fine.moveTo(x+dir*14,14);
        fine.cubicTo(x+dir*18.5f,13.2f,x+dir*19,15.7f,x+dir*22.4f,16.6f);
        fine.cubicTo(x+dir*18.6f,18.1f,x+dir*15.3f,16.5f,x+dir*14,14);
        fine.cubicTo(x+dir*13.2f,18.5f,x+dir*15.7f,19,x+dir*16.6f,22.4f);
        fine.cubicTo(x+dir*18.1f,18.6f,x+dir*16.5f,15.3f,x+dir*14,14);
        lozenge(ornament,x+dir*59,7.35f,3.3f,1.1f);
        lozenge(ornament,x+dir*7.35f,50,1.05f,2.8f);
        fine.moveTo(x+dir*63,7.35f); fine.quadTo(x+dir*85,7.25f,x+dir*108,4.95f);
        fine.moveTo(x+dir*7.35f,53.5f); fine.quadTo(x+dir*7.35f,65,x+dir*4.95f,79);
        // A tapered cut ends before the open edge of each pane.
        rail.moveTo(x+dir*2.6f,h-22);rail.lineTo(x+dir*2.6f,h-15);
        rail.cubicTo(x+dir*2.6f,h-11.6f,x+dir*3.45f,h-9.4f,x+dir*5.85f,h-6.86f);
        fine.moveTo(x+dir*4.95f,h-26);
        fine.cubicTo(x+dir*4.95f,h-18,x+dir*3.24f,h-13.12f,x+dir*5.85f,h-6.86f);
        rail.moveTo(x+dir*5.85f,h-6.86f);
        rail.lineTo(x+dir*7.84f,h-6.22f);
        rail.lineTo(x+dir*8.86f,h-4.52f);
        rail.lineTo(x+dir*6.81f,h-5.04f);
        rail.close();
    }
    void opening(){
        float x=w*.5f,y=16.5f;
        // A needle-thin sign cut in the surface. No backing or button ring.
        stamp.moveTo(x-14,y);
        stamp.cubicTo(x-9,y-1.2f,x-6.8f,y-5.75f,x,y-5.75f);
        stamp.cubicTo(x+6.8f,y-5.75f,x+9,y-1.2f,x+14,y);
        stamp.cubicTo(x+9,y+1.2f,x+6.8f,y+5.75f,x,y+5.75f);
        stamp.cubicTo(x-6.8f,y+5.75f,x-9,y+1.2f,x-14,y);
        stamp.close();
        iris.addCircle(x,y,3.9f,Path.Direction.CW);
        slit.addCircle(x,y,1.6f,Path.Direction.CW);
        for(int s=-1;s<=1;s+=2){
            stamp.moveTo(x+s*14,y);stamp.quadTo(x+s*23,y-1.25f,x+s*32,y-1.25f);
            stamp.moveTo(x+s*14,y);stamp.quadTo(x+s*23,y+1.25f,x+s*32,y+1.25f);
            lozenge(iris,x+s*35,y,2.45f,1.32f);
            iris.moveTo(x+s*38,y);iris.lineTo(x+s*62,y);
            iris.moveTo(x+s*7,y-5.65f);iris.quadTo(x+s*13,y-2.65f,x+s*18,y-2.8f);
            iris.moveTo(x+s*7,y+5.65f);iris.quadTo(x+s*13,y+2.65f,x+s*18,y+2.8f);
        }
        glow.setShader(new RadialGradient(x,y,31f,alpha(ink,13),alpha(ink,0),Shader.TileMode.CLAMP));
    }
    protected void onBoundsChange(Rect b){
        w=b.width()/unit; h=b.height()/unit;
        for(Path p:new Path[]{plate,outside,rail,echo,ornament,fine,stamp,iris,slit})p.rewind();
        if(w<80||h<38)return;
        plate.addRoundRect(0,0,w,h,15,15,Path.Direction.CW);
        int[] colors=header ?new int[]{0xa31e3850,0x82213a50,0x68183348}:new int[]{0x521f384e,0x29122f47,0x38132e43,0x6511273b};
        wash.setShader(new LinearGradient(0,0,w*.23f,h,colors,null,Shader.TileMode.CLAMP));
        contour(outside,.35f,15);contour(rail,2.6f,22);contour(echo,4.95f,26);
        if(w>246&&h>96){corner(0,1);corner(w,-1);}
        if(!header && withEye && w>160 && h>96)opening();
    }
    void gouge(Canvas c,Path path,float stroke,int light){
        if(path.isEmpty())return;
        cavity.setStrokeWidth(stroke*1.4f);cavity.setAlpha((int)(light*1.08f));
        catching.setStrokeWidth(stroke);catching.setAlpha(light);
        c.drawPath(path,cavity);
        int mark=c.save();
        c.translate(.19f,header?.37f:-.37f);c.drawPath(path,catching);c.restoreToCount(mark);
    }
    @Override public void getOutline(Outline outline){
        outline.setRoundRect(getBounds(),unit*15f);
        outline.setAlpha(0f);
    }
    @Override public void draw(Canvas c){
        int mark=c.save();c.translate(getBounds().left,getBounds().top);c.scale(unit,unit);
        if(opacity!=255)c.saveLayerAlpha(0,0,w,h,opacity);
        c.clipPath(plate);c.drawPaint(wash);c.drawPaint(ripple);
        int inv=c.save();
        if(!header){c.translate(0,h);c.scale(1,-1);}
        gouge(c,outside,.49f,99);gouge(c,rail,.47f,140);gouge(c,echo,.34f,103);
        gouge(c,ornament,.47f,153);gouge(c,fine,.39f,111);
        c.restoreToCount(inv);
        if(!stamp.isEmpty()){
            c.drawCircle(w*.5f,16.5f,31,glow);
            gouge(c,stamp,.66f,182);gouge(c,iris,.52f,161);
            catching.setStyle(Paint.Style.FILL);catching.setAlpha(190);c.drawPath(slit,catching);
            catching.setStyle(Paint.Style.STROKE);
        }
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
        for(Paint paint:new Paint[]{wash,ripple,cavity,catching,glow})paint.setColorFilter(f);
        invalidateSelf();
    }
    public int getOpacity(){return PixelFormat.TRANSLUCENT;}
}
