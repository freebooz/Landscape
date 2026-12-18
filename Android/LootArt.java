import java.awt.*;
import java.awt.geom.*;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;
import java.io.File;
class LootArt{
 static Graphics2D g;
 static void text(String s,int sz,int x,int y,int color){
  g.setFont(new Font("Microsoft YaHei",Font.BOLD,sz));g.setColor(new Color(color));g.drawString(s,x-g.getFontMetrics().stringWidth(s)/2,y);
 }
 static void gem(int x,int y,Color c,int k){
  g.setColor(c);g.fillPolygon(new int[]{x-k,x,x+k,x},new int[]{y,y-k*2,y,y+k*2},4);
  g.setColor(c.brighter());g.fillPolygon(new int[]{x-k,x,x},new int[]{y,y-k*2,y+k},3);
  g.setColor(Color.WHITE);g.fillPolygon(new int[]{x-k,x,x-k/3},new int[]{y,y-k*2,y-k/7},3);
 }
 public static void main(String[] args)throws Exception{
  String[] name={"凝露药剂","星辉结晶","岩心护符","赤焰獠牙","霜羽","金叶币","背包","拾取","行囊     ·     点击物品使用","奥术飞弹","炽焰火球","冰环"};
  String[] info={"恢复 45 生命","重置技能冷却","立即获得护盾","强化下三次攻击","冰冻附近敌人","消耗 3 枚换药剂"};
  int[] cs={0x45f2a8,0xb698ff,0xffbe4f,0xff7046,0x85e6ff,0xffdd75};
  for(int i=0;i<12;i++){
   int w=(i==6||i==7)?256:512,h=i<6?256:128;
   var im=new BufferedImage(w,h,BufferedImage.TYPE_INT_ARGB);g=im.createGraphics();
   g.setRenderingHint(RenderingHints.KEY_ANTIALIASING,RenderingHints.VALUE_ANTIALIAS_ON);
   g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING,RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
   if(i<6){
    Color c=new Color(cs[i]);
    g.setPaint(new GradientPaint(0,0,new Color(0x22404a),0,h,new Color(0x10232f)));g.fillRoundRect(2,2,508,252,37,37);
    g.setColor(new Color(138,205,188,110));g.setStroke(new BasicStroke(3));g.drawRoundRect(2,2,507,251,37,37);
    g.setPaint(new RadialGradientPaint(110,125,103,new float[]{0,1},new Color[]{new Color(cs[i]),new Color(cs[i]&0xffffff,true)}));g.fillOval(7,22,206,206);
    g.setColor(c);
    if(i==0){g.fillRoundRect(87,51,46,75,14,14);g.fillOval(51,80,118,116);g.setColor(Color.WHITE);g.fillRect(101,102,18,68);g.fillRect(76,127,68,18);g.setColor(new Color(0xe4b67c));g.fillRoundRect(81,42,58,19,7,7);}
    if(i==1){gem(74,146,c,22);gem(140,146,c,29);gem(110,104,c,40);}
    if(i==2){g.fillPolygon(new int[]{110,49,59,110,161,171},new int[]{46,73,154,201,154,73},6);gem(110,117,new Color(0x7558b3),30);}
    if(i==3){Path2D p=new Path2D.Double();p.moveTo(55,65);p.lineTo(148,44);p.quadTo(180,155,65,204);p.quadTo(110,114,55,65);g.fill(p);g.setColor(Color.WHITE);g.drawLine(132,86,95,165);}
    if(i==4){g.rotate(.58,110,125);g.fillOval(76,36,68,154);g.setColor(new Color(0x346c97));g.setStroke(new BasicStroke(6));g.drawLine(110,63,110,211);for(int j=0;j<4;j++)g.drawLine(110,106+22*j,148,71+22*j);g.rotate(-.58,110,125);}
    if(i==5){g.fillOval(42,60,136,136);g.setColor(new Color(0xba6b19));g.fillOval(55,73,110,110);gem(110,128,c,23);}
    text(name[i],45,331,87,0xfff1c6);text(info[i],29,331,143,0xc5dfdc);
   }else if(i<8){
    g.setColor(new Color(10,28,40,212));g.fillRoundRect(2,3,251,120,55,55);
    g.setColor(new Color(0xedcd85));g.setStroke(new BasicStroke(4));g.drawRoundRect(3,4,249,118,55,55);
    if(i==6){g.drawRoundRect(32,46,57,49,8,8);g.drawRoundRect(46,33,29,19,10,10);g.drawLine(33,64,87,64);g.fillRect(56,60,9,14);}
    else gem(63,64,new Color(0x50e9a7),18);
    text(name[i],50,161,82,0xfff1c6);
   }else text(name[i],i==8?37:60,256,86,0xffefc5);
   g.dispose();ImageIO.write(im,"png",new File(args[0],"Bag"+i+".png"));
  }
 }
}
