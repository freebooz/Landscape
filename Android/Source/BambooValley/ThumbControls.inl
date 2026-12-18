// Right and bottom offsets in a 360-unit landscape safe area. One definition
// for painting and finger hit tests. First five indices match the spell table.
struct FThumbKey { float Right,Bottom,Diameter; };
static constexpr FThumbKey ThumbKeys[]={
 {128,40,60}, {50,50,76}, {140,108,56}, {93,150,50}, {36,125,54}, {34,193,48}
};
struct FThumbLayout {
 FVector2D Size,Stick,Corner;
 double U;
 FThumbLayout(const FGeometry& G,int32 Density){
  Size=G.GetLocalSize();
  const auto Insets=FAndroidWindow::GetSafezone(false);
  const double Left=Size.X*FMath::Clamp(Insets.X,0.,.16);
  const double Right=Size.X*FMath::Clamp(Insets.Z,0.,.16);
  const double Bottom=Size.Y*FMath::Clamp(Insets.W,0.,.12);
  const double Height=Size.Y-Bottom-Size.Y*FMath::Clamp(Insets.Y,0.,.12);
  const double Physical=Density/(160.*G.GetAccumulatedLayoutTransform().GetScale());
  U=FMath::Clamp(Physical>0?Physical:Height/360.,Height/414.,Height/318.);
  U=FMath::Min(U,(Size.X-Left-Right)/520.);
  Corner=FVector2D(Size.X-Right,Size.Y-Bottom);
  Stick=FVector2D(Left+81*U,Corner.Y-83*U);
 }
 FVector2D Center(int i)const{return Corner-FVector2D(ThumbKeys[i].Right,ThumbKeys[i].Bottom)*U;}
 int Hit(FVector2D At)const{
  for(int k=0;k<6;k++)if((At-Center(k)).SizeSquared()<=FMath::Square(.5*U*ThumbKeys[k].Diameter))return k;
  return -1;
 }
};
class SThumbControls final:public SLeafWidget {
 using XY=FVector2D;
 TSharedPtr<FState> Data;
 int MoveId=-1,LookId=-1,JumpId=-1;
 int32 Density=0;
 XY Start=XY::ZeroVector,Last=XY::ZeroVector,Base=XY::ZeroVector;
 bool Panning=false;
 FSlateRoundedBoxBrush Circle{FLinearColor::White};
 void EndPointer(int Id){
  if(Id==MoveId){Data->Move=XY::ZeroVector;MoveId=-1;}
  if(Id==LookId){LookId=-1;Panning=false;}
  if(Id==JumpId)JumpId=-1;
 }
 void Step(XY Pos,double U){
  XY Vec=(Pos-Base)/(31*U);
  const double Dist=Vec.Size();
  Data->Move=Dist<.08?XY::ZeroVector:Vec.GetSafeNormal()*FMath::Clamp((Dist-.08)/.92,0.,1.);
 }
public:
 SLATE_BEGIN_ARGS(SThumbControls){} SLATE_END_ARGS()
 void Construct(const FArguments&,TSharedPtr<FState> In){
  Data=In;
  FAndroidApplicationMisc::GetPhysicalScreenDensity(Density);
  ForceVolatile(true);
 }
 virtual FVector2D ComputeDesiredSize(float)const override{return XY::ZeroVector;}
 virtual void OnMouseCaptureLost(const FCaptureLostEvent& E)override{EndPointer(E.PointerIndex);}
 void Clear(){
  Data->Move=Data->Look=XY::ZeroVector;Data->JumpPresses=0;
  MoveId=LookId=JumpId=-1;Panning=false;
 }
 virtual FReply OnTouchStarted(const FGeometry& G,const FPointerEvent& E)override{
  if(Data->Open||Data->HP<=0)return FReply::Handled();
  const FThumbLayout H(G,Density);
  const XY At=G.AbsoluteToLocal(E.GetScreenSpacePosition());
  const int Id=E.GetPointerIndex(),K=H.Hit(At);
  EndPointer(Id);
  if(K>=0){
   Data->Pulse[K]=.145f;
   if(K==5){
    if(Data->Casting!=0&&Data->Stun<=0&&JumpId<0&&Data->JumpCount+Data->JumpPresses<2){
     JumpId=Id;++Data->JumpPresses;
    }
   }else if(Data->Trigger)Data->Trigger(K);
  }else if(At.X<H.Size.X*.38&&At.Y>H.Size.Y*.39&&MoveId<0){
   MoveId=Id;
   Base=At;
   Base.X=FMath::Clamp(Base.X,H.Stick.X-25*H.U,H.Size.X*.35);
   Base.Y=FMath::Clamp(Base.Y,H.Size.Y*.43,H.Corner.Y-54*H.U);
   Step(At,H.U);
  }else if(LookId<0&&At.X>H.Size.X*.33){
   LookId=Id;Start=Last=At;Panning=false;
  }
  // Capture this finger only. A camera drag crossing a spell can never cast.
  return FReply::Handled().CaptureMouse(SharedThis(this));
 }
 virtual FReply OnTouchMoved(const FGeometry& G,const FPointerEvent& E)override{
  if(Data->Open||Data->HP<=0)return FReply::Handled();
  const int Id=E.GetPointerIndex();
  const XY At=G.AbsoluteToLocal(E.GetScreenSpacePosition());
  const FThumbLayout H(G,Density);
  if(Id==MoveId)Step(At,H.U);
  else if(Id==LookId){
   if(!Panning&&(At-Start).Size()>2*H.U)Panning=true;
   if(Panning){Data->Look+=(At-Last)/H.Size.Y;Last=At;}
  }
  return FReply::Handled();
 }
 virtual FReply OnTouchEnded(const FGeometry&,const FPointerEvent& E)override{
  EndPointer(E.GetPointerIndex());
  return FReply::Handled().ReleaseMouseCapture();
 }
 virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& L,int32 Z,const FWidgetStyle&,bool)const override{
  if(Data->Open)return Z;
  const FThumbLayout H(G,Density);
  const double U=H.U;
  auto disc=[&](int Layer,XY P,double D,C Col,const FSlateBrush* B=nullptr){
   FSlateDrawElement::MakeBox(L,Z+Layer,G.ToPaintGeometry(FVector2f(D,D),FSlateLayoutTransform(FVector2f(P.X-D*.5,P.Y-D*.5))),B?B:&Circle,ESlateDrawEffect::None,Col);
  };
  auto ring=[&](int Layer,XY P,double Radius,C Col,float Width,float Part=1.f){
   TArray<FVector2f> Points;
   int Steps=FMath::Max(1,FMath::CeilToInt(40*Part));Points.Reserve(Steps+1);
   for(int j=0;j<=Steps;j++){
    float A=2*PI*Part*j/Steps;
    Points.Emplace(P.X+Radius*FMath::Sin(A),P.Y-Radius*FMath::Cos(A));
   }
   FSlateDrawElement::MakeLines(L,Z+Layer,G.ToPaintGeometry(),MoveTemp(Points),ESlateDrawEffect::None,Col,true,Width*U);
  };
  auto line=[&](int Layer,XY At,TArray<FVector2f> Points,C Col,float Width){
   for(auto& Pt:Points)Pt=FVector2f(At.X+Pt.X*U,At.Y+Pt.Y*U);
   FSlateDrawElement::MakeLines(L,Z+Layer,G.ToPaintGeometry(),MoveTemp(Points),ESlateDrawEffect::None,Col,true,Width*U);
  };
  auto label=[&](XY At,double Size,const FString& Str){
   const int Font=FMath::Max(9,FMath::RoundToInt(Size));
   auto Style=FCoreStyle::GetDefaultFontStyle("Bold",Font);
   for(int j=0;j<2;j++){
    auto Org=FVector2f(At.X-Font*.41f*Str.Len(),At.Y-Font*.8f+(j?0:1.6f));
    FSlateDrawElement::MakeText(L,Z+6+j,G.ToPaintGeometry(FVector2f(120,50),FSlateLayoutTransform(Org)),Str,Style,ESlateDrawEffect::None,j?C::White:C::Black);
   }
  };
  const XY Stick=MoveId<0?H.Stick:Base;
  const bool Hold=Data->Casting==0||Data->Stun>0;
  const C Pearl(.88,.95,1,.63),Lock(.82,.56,1,.94);
  disc(0,Stick,100*U,C(.006,.018,.026,.32));
  ring(1,Stick,50*U,Hold?Lock:C(.86,.96,1,.36),1.25f);
  for(int j=0;j<4;j++){
   const XY Ray(FMath::Cos(PI*j*.5),FMath::Sin(PI*j*.5));
   disc(1,Stick+Ray*(44*U),3.0*U,Pearl);
  }
  XY Knob=Stick+Data->Move*((Hold?9:34)*U);
  disc(1,Knob,36*U,Hold?C(.2,.035,.49,.69):C(.78,.94,1,.17));
  ring(2,Knob,18*U,Hold?Lock:Pearl,1.5f);
  if(Hold){
   line(3,Knob,{{-5,0},{-5,-6},{0,-10},{5,-6},{5,0}},C::White,2);
   line(3,Knob,{{-8,1},{8,1},{8,8},{-8,8},{-8,0}},C::White,2);
  }
  for(int k=0;k<6;k++){
   const XY P=H.Center(k);
   const double D=ThumbKeys[k].Diameter*U;
   const float Pulse=Data->Pulse[k]/.145f;
   const bool Active=Data->Casting==k;
   if(k==5){
    disc(0,P,D*.89,C(.008,.022,.035,.44));
    ring(1,P,D*.44,Pearl,1.2f);
    const int Used=Hold?2:Data->JumpCount;
    const C Off(.4,.54,.58,.38);
    line(2,P,{{-9,-3},{0,-11},{9,-3}},Used<2?C(.68,1,.88):Off,2.6f);
    line(2,P,{{-9,8},{0,0},{9,8}},Used<1?Pearl:Off,2.6f);
   }else{
    const float Cd=Data->CD[k];
    const bool Cool=Cd>0&&!Active;
    const bool Busy=Data->Stun>0||(Data->Casting>=0&&k<2&&!Active);
    const bool LowTide=Data->Tide<TideCost[k];
    const bool Dry=!Active&&!Cool&&(Data->Mana<ManaCost[k]||LowTide);
    disc(1,P,D*(Pulse>0?.91:1.),Cool?C(.145,.16,.24,.95):Dry?C(.07,.16,.39):Busy?C(.47,.54,.65,.87):C::White,&Data->Icons[k]);
    if(Cool){
     ring(3,P,D*.461,C(1,.81,.34,.94),2.1f,FMath::Clamp(1-Cd/Reload[k],.001f,1.f));
     label(P,D*.29,FString::FromInt(FMath::CeilToInt(Cd)));
    }else if(Dry)label(P,LowTide?D*.18:D*.23,LowTide?TEXT("TIDE"):TEXT("MP"));
    else if(Active)ring(3,P,D*.52,k?C(1,.63,.16):C(.77,.51,1),2.3f,1-Data->Left/Data->Length);
   }
   if(Pulse>0)ring(4,P,D*(.54+.085*(1-Pulse)),C(1,.92,.67,Pulse),2.5f);
  }
  return Z+8;
 }
};
