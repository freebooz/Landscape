import java.awt.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import java.io.File;
import javax.imageio.ImageIO;
class ValleyIcon {
    static Graphics2D g;
    static void color(int n){g.setColor(new Color(n));}
    static void leaf(double x,double y,double angle,double size,int tint){
        var m=g.getTransform(); g.translate(x,y);g.rotate(angle);g.scale(size,size);
        Path2D p=new Path2D.Double();p.moveTo(0,0);p.curveTo(16,-12,54,-15,86,3);p.curveTo(53,0,31,15,0,0);color(tint);g.fill(p);g.setTransform(m);
    }
    static void stalk(int x,int w,double tilt,int tint){
        var m=g.getTransform();g.translate(x,136);g.rotate(tilt);
        for(int i=-3;i<4;i++){
            int y=i*72;color(tint);g.fillRoundRect(0,y,w,70,6,5);g.fillRoundRect(-2,y+67,w+4,4,3,3);
            color(0x387a65);g.fillRect(w-4,y+4,2,60);
        }g.setTransform(m);
    }
    static void draw(int size,File f)throws Exception{
        var im=new BufferedImage(size,size,BufferedImage.TYPE_INT_RGB);
        g=im.createGraphics();g.setRenderingHint(RenderingHints.KEY_ANTIALIASING,RenderingHints.VALUE_ANTIALIAS_ON);g.scale(size/256.,size/256.);
        g.setPaint(new GradientPaint(25,0,new Color(0x06303a),170,242,new Color(0x489984)));g.fillRect(0,0,256,256);
        g.setPaint(new GradientPaint(120,50,new Color(0xffedba),120,196,new Color(0xf0a044)));g.fillOval(56,49,152,152);
        color(0x437c6a);g.fillPolygon(new int[]{0,50,110,138,191,230,256,256,0},new int[]{120,111,167,141,104,151,124,256,256},9);
        color(0x145456);g.fillPolygon(new int[]{0,42,112,161,214,256,256,0},new int[]{94,133,163,175,144,135,256,256},8);
        Path2D trail=new Path2D.Double();trail.moveTo(139,155);trail.curveTo(75,175,194,176,119,198);trail.curveTo(91,207,58,211,47,256);trail.lineTo(148,256);trail.curveTo(103,222,191,209,160,187);trail.curveTo(145,177,110,175,139,155);color(0xffce75);g.fill(trail);
        stalk(10,20,-.025,0x0a3536);stalk(45,17,-.145,0x073536);stalk(210,13,.14,0x093a39);stalk(236,19,.05,0x052935);
        g.setStroke(new BasicStroke(3));color(0x073536);g.drawLine(50,138,108,84);g.drawLine(91,99,121,92);
        leaf(78,111,-1.38,.84,0x084039);leaf(89,102,-.79,.76,0x0a4037);leaf(100,97,-.09,.74,0x094039);leaf(68,120,.15,.86,0x103e35);
        leaf(206,131,-2.48,.51,0x113f35);leaf(214,137,2.65,.66,0x0c4338);leaf(203,129,3.04,.67,0x104337);
        leaf(35,68,-.54,.64,0x62b78c);leaf(38,67,.05,.49,0x78bf8c);leaf(37,68,-1.2,.67,0x71aa79);
        g.dispose();f.getParentFile().mkdirs();ImageIO.write(im,"png",f);
    }
    public static void main(String[] args)throws Exception{
        String[] names={"","-ldpi","-mdpi","-hdpi","-xhdpi","-xxhdpi","-xxxhdpi"};
        int[] sizes={48,36,48,72,96,144,192};
        for(int i=0;i<sizes.length;i++)draw(sizes[i],new File(args[0]+"/drawable"+names[i]+"/icon.png"));
        draw(512,new File("Android/Icon.png"));
    }
}
