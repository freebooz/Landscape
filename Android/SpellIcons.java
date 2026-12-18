import java.awt.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import java.io.File;
import javax.imageio.ImageIO;
class SpellIcons {
 static Graphics2D g;
 static void star(double x,double y,double r,int k) {
  Path2D p=new Path2D.Double();
  for(int i=0;i<k*2;i++) {
   double t=i*Math.PI/k,rad=i%2==0?r:r*.32;
   double a=x+rad*Math.cos(t),b=y+rad*Math.sin(t);
   if(i==0)p.moveTo(a,b);else p.lineTo(a,b);
  }p.closePath();g.fill(p);
 }
 static void symbol(int i) {
  if(i==0){
    star(11,-11,29,4);star(-23,-22,10,4);
    g.draw(new Arc2D.Double(-33,-33,64,64,-40,278,Arc2D.OPEN));
    g.fillPolygon(new int[]{-36,1,4,-11},new int[]{36,-9,-2,19},4);
  }else if(i==1) {
    Path2D p=new Path2D.Double();p.moveTo(-5,36);p.curveTo(-45,21,-20,-12,-24,-15);p.lineTo(-14,-6);
    p.curveTo(-3,-16,1,-23,-5,-39);p.curveTo(23,-28,14,4,25,-11);p.curveTo(37,12,22,32,5,36);
    p.curveTo(17,16,3,6,2,1);p.curveTo(-1,14,-15,19,-5,36);g.fill(p);
  }else if(i==2){
   for(int j=0;j<6;j++){g.rotate(Math.PI/3);g.drawLine(0,0,0,-35);g.drawLine(0,-18,-10,-28);g.drawLine(0,-18,10,-28);}
   g.drawOval(-31,-31,62,62);star(0,0,13,6);
  }else if(i==3){
   g.fillRoundRect(-8,-33,16,49,4,4);g.fillRoundRect(-24,-17,48,16,4,4);
   for(int j=0;j<2;j++){g.scale(-1,1);Path2D p=new Path2D.Double();p.moveTo(1,34);p.quadTo(7,12,34,8);p.quadTo(30,31,1,34);g.fill(p);}
  }else{
   Path2D p=new Path2D.Double();p.moveTo(0,-35);p.lineTo(-29,-23);p.quadTo(-29,19,0,36);p.quadTo(29,19,29,-23);p.closePath();g.draw(p);star(0,-4,20,4);
  }
 }
 public static void main(String[] args)throws Exception {
  File dir=new File(args[0]);dir.mkdirs();
  int[] colors={0xb065ff,0xff5715,0x39b5ff,0x18df92,0xffb831};
  for(int i=0;i<5;i++){
   BufferedImage im=new BufferedImage(256,256,BufferedImage.TYPE_INT_ARGB);
   g=im.createGraphics();g.setRenderingHint(RenderingHints.KEY_ANTIALIASING,RenderingHints.VALUE_ANTIALIAS_ON);g.translate(128,128);g.scale(2,2);
   Color c=new Color(colors[i]);g.setColor(new Color(0,6,19,175));g.fillOval(-62,-59,124,123);
   g.setPaint(new RadialGradientPaint(0,13,69,new float[]{0,.73f,1},new Color[]{c.darker(),new Color(11,21,41),c}));g.fillOval(-58,-58,116,116);
   g.setColor(new Color(255,226,163));g.setStroke(new BasicStroke(2));g.drawOval(-58,-58,116,116);
   g.setColor(c);g.drawOval(-52,-52,104,104);
   for(int j=0;j<4;j++){g.rotate(Math.PI/2);star(0,-55,7,4);}
   g.setStroke(new BasicStroke(5,BasicStroke.CAP_ROUND,BasicStroke.JOIN_ROUND));
   g.setColor(c);g.translate(0,3);symbol(i);g.translate(0,-3);g.setColor(Color.WHITE);symbol(i);
   g.dispose();ImageIO.write(im,"png",new File(dir,"Spell"+i+".png"));
  }
 }
}
