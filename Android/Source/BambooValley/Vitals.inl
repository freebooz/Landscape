// All three gauges, the tide marker and the faceted crest share one Slate mesh.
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
 strip(18,5,164,44,Shadow,Shadow,12);
 strip(18,3,164,43,Frame,Bronze,12);
 strip(18,4,162,41,Ink,Ink,11);
 auto gauge=[&](float Y,float Width,float H,float Fill,float Trail,C Bright,C Deep){
  const float X=35,End=Width*Fill;
  strip(X,Y,Width,H,Track,Track,4);
  if(Trail>Fill)strip(X,Y,Width*Trail,H,C(1,.51,.21),C(.69,.12,.04),4);
  strip(X,Y,End,H,Bright,Deep,4);
  strip(X,Y,End,1,C(1,1,1,.54),C(1,1,1,.13),.34f);
 };
 const C HP=State.Hurt>0?C(1,.55,.31):Low?C(1,.08f+.30f*Pulse,.04):C(.99,.105,.115);
 gauge(6,141,13,State.HP/100,State.HealthTrail/100,HP,C(.48,.012,.045));
 gauge(21,137,11,State.Mana/MaxMana,0,State.NeedMana>0?C(.53,.86,1):C(.044,.56,1),C(.012,.078,.52));
 const float Ratio=float(State.Tide)/MaxTide;
 const C Crest=State.TideFlash>0||State.Tide==MaxTide?Light:C(1,.68,.12);
 gauge(34,133,9,Ratio,0,Crest,C(.59,.22,.023));
 // The moving bead reads against both the dark track and the amber fill.
 const float Tip=35+FMath::Max(0.f,133*Ratio-2);
 if(State.Tide>0){
  const float R=2.2f+State.TideFlash*3;
  quad({Tip,38.5f-R},{Tip+R,38.5f},{Tip,38.5f+R},{Tip-R,38.5f},C::White,Light);
 }
 strip(18,46,49,12,Ink,Shadow,5);
 if(State.Armor>0){
  strip(35,2,141,4,Ink,Ink,2);
  strip(35,2,141*State.Armor/ShieldCapacity,3,C::White,C(.23,.95,.9),1);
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
 caption(40,5.4f,8.5f,TEXT("HP"),C::White);
 caption(90,5.4f,8.5f,FString::Printf(TEXT("%d / 100"),FMath::CeilToInt(State.HP)),C::White);
 caption(40,20,8.2f,TEXT("MP"),C::White);
 caption(90,20,8.2f,FString::Printf(TEXT("%d / 100"),FMath::FloorToInt(State.Mana)),C::White);
 caption(40,32.4f,7.6f,TEXT("TIDE"),C::White);
 caption(90,32.4f,7.6f,FString::Printf(TEXT("%d / 100"),State.Tide),C::White);
 caption(27,45.6f,7.6f,FString::Printf(TEXT("%02d K.O."),State.Kills),Light);
 if(State.NeedTide>0)caption(70,46,8.4f,TEXT("LOW TIDE"),Light);
 else if(State.NeedMana>0)caption(70,46,8.4f,TEXT("LOW MP"),C(.52,.89,1));
}
