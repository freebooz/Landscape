import java.awt.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import java.util.Random;
import javax.imageio.ImageIO;
import java.io.File;
class Canopy{
 public static void main(String[] a)throws Exception{
  Random r=new Random(917);int n=1024;
  BufferedImage im=new BufferedImage(n,n,BufferedImage.TYPE_INT_RGB);
  Graphics2D g=im.createGraphics();g.setRenderingHint(RenderingHints.KEY_ANTIALIASING,RenderingHints.VALUE_ANTIALIAS_ON);
  for(int b=0;b<83;b++){
   double x=r.nextInt(n),y=r.nextInt(n),ang=r.nextDouble()*6.28;
   int k=r.nextInt(75)+96;
   g.setColor(new Color(k,k,k,157));
   for(int j=0;j<27;j++){
    double u=x+r.nextGaussian()*45,v=y+r.nextGaussian()*40,dir=ang+r.nextGaussian()*.72;
    for(int ix=-1;ix<=1;ix++)for(int iy=-1;iy<=1;iy++){
     g.setTransform(new AffineTransform());g.translate(u+n*ix,v+n*iy);g.rotate(dir);
     g.setStroke(new BasicStroke(1.25f));g.drawLine(0,0,43,0);
     for(int l=0;l<5;l++){
      AffineTransform m=g.getTransform();g.translate(8*l,0);g.rotate((l%2==0?1:-1)*.64);
      g.fillOval(0,-3,32,7);g.setTransform(m);
     }
    }
   }
  }
  g.dispose();ImageIO.write(im,"png",new File(a[0]));
 }
}
