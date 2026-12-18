// Draw the two gauges, quarter marks and faceted crest as one Slate mesh.
// All coordinates are relative to the top left of the safe area.
static void PaintVitals(const FGeometry& G,FSlateWindowElementList& List,int32 Layer,const FState& State){
 using Point=FVector2f;
 const auto Size=G.GetLocalSize();
 const auto Safe=FAndroidWindow::GetSafezone(false);
 const float Unit=FMath::Min(float(Size.Y/360.),float(Size.X/600.));
 const Point Origin(float(Size.X*FMath::Clamp(Safe.X,0.,.16))+13*Unit,
                    float(Size.Y*FMath::Clamp(Safe.Y,0.,.12))+9*Unit);
 const auto& Transform=G.GetAccumulatedRenderTransform();
 TArray<FSlateVertex> Vertices;
 TArray<SlateIndex> Indices;
 Vertices.Reserve(220);Indices.Reserve(330);
 auto vertex=[&](Point P,C Tint){
  Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
    Transform,Origin+P*Unit,Point(.5f,.5f),Tint.ToFColorSRGB()));
 };
 auto quad=[&](Point A,Point B,Point D,Point E,C Top,C Bottom){
  const SlateIndex N=Vertices.Num();
  vertex(A,Top);vertex(B,Top);vertex(D,Bottom);vertex(E,Bottom);
  Indices.Add(N);Indices.Add(N+1);Indices.Add(N+2);
  Indices.Add(N);Indices.Add(N+2);Indices.Add(N+3);
 };
 // Sloping tips keep even a nearly empty gauge within its track.
 auto strip=[&](float X,float Y,float Width,float H,C Top,C Bottom,float Cut=0.f){
  if(Width<=0)return;
  Cut=FMath::Min(Width,Cut);
  quad({X,Y},{X+Width,Y},{X+Width-Cut,Y+H},{X,Y+H},Top,Bottom);
 };
 const C Ink(.004,.012,.024,.94),Rim(.87,.61,.24),Bronze(.28,.14,.048);
 const C Track(.014,.032,.057),Shadow(.002,.005,.012,.66),Light(.94,.88,.56);
 const bool Low=State.HP>0&&State.HP<=25;
 const float Pulse=.5f+.5f*FMath::Sin(State.Time*5);
 const C Frame=Low?C(1,.08f+.27f*Pulse,.05):Rim;
 strip(18,6,164,34,Shadow,Shadow,11);
 strip(18,4,164,33,Frame,Bronze,11);
 strip(18,5,162,30.8f,Ink,Ink,10);
 auto gauge=[&](float Y,float Width,float H,float Fill,float Trail,C Bright,C Deep){
  const float X=35,End=Width*Fill;
  strip(X,Y,Width,H,Track,Track,4);
  if(Trail>Fill)strip(X,Y,Width*Trail,H,C(1,.51,.21),C(.69,.12,.04),4);
  strip(X,Y,End,H,Bright,Deep,4);
  strip(X,Y,End,1,C(1,1,1,.54),C(1,1,1,.13),.34f);
  for(int n=1;n<4;n++){
   const float At=X+(Width-2)*.25f*n;
   strip(At,Y,1,3,Shadow,Shadow);
   strip(At,Y+H-2,1,2,Shadow,Shadow);
  }
 };
 const C HP=State.Hurt>0?C(1,.40,.16):Low?C(1,.07f+.22f*Pulse,.04):C(.057,.89,.49);
 gauge(7,141,14,State.HP/100,State.HealthTrail/100,HP,Low?C(.41,.013,.019):C(.004,.23,.145));
 gauge(23,136,10.6f,State.Mana/MaxMana,0,State.NeedMana>0?C(.53,.86,1):C(.044,.56,1),C(.012,.078,.52));
 strip(19,36,49,12,Ink,Shadow,5);
 if(State.Armor>0){
  strip(69,37,100,5,Ink,Ink,2);
  strip(70,38,98*State.Armor/ShieldCapacity,3,Light,C(1,.44,.035),1);
 }
 // A jade star cut from alternating light and dark facets.
 auto gem=[&](float W,float H,C Top,C Bottom){
  quad({19,20-H},{19+W,20},{19,20+H},{19-W,20},Top,Bottom);
 };
 gem(19,20,Frame,Bronze);gem(17.4f,18.4f,Ink,Ink);
 gem(14.3f,15.6f,Rim,Bronze);gem(13.4f,14.6f,C(.012,.24,.22),C(.005,.036,.058));
 for(float Dir:{-1.f,1.f}){
  quad({19,8},{19+Dir*2.7f,17},{19+Dir*10,20},{19,20},Light,Dir>0?C(.15,.93,.71):C::White);
  quad({19,20},{19+Dir*10,20},{19+Dir*2.7f,23},{19,32},Dir<0?C(.16,.8,.66):C::White,Light);
 }
 gem(2.5f,4.9f,C(.99,1,.85),C(.44,1,.92));
 const auto* Brush=FCoreStyle::Get().GetBrush("WhiteBrush");
 FSlateDrawElement::MakeCustomVerts(List,Layer+3,Brush->GetRenderingResource(Point(1,1),1.f),Vertices,Indices,nullptr,0,0);
 auto caption=[&](float X,float Y,float FontSize,const FString& Text,C Color){
  auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(8,FMath::RoundToInt(FontSize*Unit)));
  for(int j=0;j<2;j++){
   const Point Pos=Origin+Point(X,Y+(j?0:1))*Unit;
   FSlateDrawElement::MakeText(List,Layer+4+j,G.ToPaintGeometry(Point(120,20)*Unit,FSlateLayoutTransform(Pos)),
    Text,Font,ESlateDrawEffect::None,j?Color:Ink);
  }
 };
 caption(40,6.1f,9,TEXT("HP"),C::White);
 caption(88,6.1f,9,FString::Printf(TEXT("%d / 100"),FMath::CeilToInt(State.HP)),C::White);
 caption(40,21.4f,8.2f,TEXT("MP"),C::White);
 caption(88,21.4f,8.2f,FString::Printf(TEXT("%d / 100"),FMath::FloorToInt(State.Mana)),C::White);
 caption(27,35.6f,7.6f,FString::Printf(TEXT("%02d K.O."),State.Kills),Light);
 if(State.NeedMana>0)caption(70,42,8.4f,TEXT("LOW MP"),C(.52,.89,1));
}
