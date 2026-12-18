#include "CoreMinimal.h"
#include "Android/AndroidWindow.h"
#include "Android/AndroidPlatformApplicationMisc.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Animation/AnimMontage.h"
#include "Misc/ConfigCacheIni.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Components/PointLightComponent.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Android/AndroidPlatformMisc.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Android/AndroidPlatformFramePacer.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Camera/CameraComponent.h"
#include "Modules/ModuleManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"

namespace Valley {
using V=FVector;
using C=FLinearColor;
const V Up(0,0,1);
const C Jade(.12f,2.1f,.77f),Gold(2.8f,1.42f,.2f),Ice(.15f,1.2f,3.6f),Violet(1.65f,.23f,3.4f),Fire(4,.45f,.08f);
float ShieldCapacity=240.f,RespawnDelay=300.f;
constexpr float DefaultHealCooldown=12.f,DefaultShieldCooldown=36.f;
float Reload[]={3.4f,1.65f,5.5f,DefaultHealCooldown,DefaultShieldCooldown};
// Charge once on key press, including channeled spells. Item effects bypass this.
constexpr float ManaCost[]={16,12,18,22,20};
constexpr float MaxMana=100, ManaDelay=1.25f, ManaRate=6;
constexpr int TideCost[]={12,0,8,0,0};
constexpr int InitialTide=50, MaxTide=100, FireHitGain=10;
// The index is shared with combat stats, loot and save-independent spawn rules.
struct FSpecies {
 const TCHAR* Name;
 float PivotZ,LabelZ,IdleHz,MoveHz;
 bool Flying;
};
static constexpr FSpecies Wildlife[]={
 {TEXT("Wasp"),165,108,1.45f,1.82f,true},
 {TEXT("Butterfly"),178,111,1.86f,2.74f,true},
 {TEXT("Bull"),91,126,.31f,.91f,false},
 {TEXT("Frog"),37,88,.42f,1.32f,false},
 {TEXT("Fox"),54,87,.32f,2.24f,false},
 {TEXT("Eagle"),200,109,.78f,1.39f,true},
 {TEXT("Wolf"),66,103,.31f,1.81f,false},
 {TEXT("Boar"),73,109,.48f,1.96f,false},
 {TEXT("Stag"),107,191,.32f,1.41f,false},
 {TEXT("Bear"),99,131,.38f,1.09f,false}
};
struct FEnemy {
 int Pack=0;V Ray;float Ram=0,RamCD=0,Remain=0;
 TWeakObjectPtr<AActor> Focus;
 V Home,Pos; float Burn=0,FireTick=0; TWeakObjectPtr<AActor> Flame,Shell;
 int Type=0;
 float Freeze=0; V Still; float Max=100,HP=100,Attack=2,Chill=0,Respawn=0,Windup=0,Flash=0,Rest=0;
 bool Alert=false,Grounded=false,Returning=false,Chasing=false;
 TWeakObjectPtr<AActor> Body,Warn;
 TWeakObjectPtr<UMaterialInstanceDynamic> Skin;
 float Phase=0,Frame=0,Blend=1,Recovery=0;
 int Clip=-1;
 V Aim;
};
struct FShot {
 int Type,Target;
 V From,To;
 float Age,Time;
 TWeakObjectPtr<UNiagaraComponent> Trail;
 TWeakObjectPtr<AActor> Mesh; float Bonus=1;
};
struct FMark {FVector2D P;float HP;bool Cold;bool Locked;int Health,Max,Family;};
struct FPopup {FVector2D XY; FString Value; C Color; float Life=0; float Side=0; float Force=1;};
struct FState {
 TArray<FPopup> Pops;
 float HP=100,Armor=0,CD[5]={},Hurt=0,Time=0;
 float Mana=MaxMana,RegenWait=0,NeedMana=0,HealthTrail=100;
 int Tide=InitialTide,JumpCount=0,JumpPresses=0;
 float NeedTide=0,TideFlash=0;
 void AddTide(int Amount){
  const int Before=Tide;
  Tide=FMath::Clamp(Tide+Amount,0,MaxTide);
  if(Tide!=Before){TideFlash=.35f;NeedTide=0;}
 }
 bool PaySpell(int K){
  if(Tide<TideCost[K]){NeedTide=.7f;return false;}
  if(Mana<ManaCost[K]){
   NeedMana=.65f;
   UE_LOG(LogTemp,Display,TEXT("Valley low MP %.1f spell %d"),Mana,K);
   return false;
  }
  Mana-=ManaCost[K];RegenWait=ManaDelay;NeedMana=0;
  AddTide(-TideCost[K]);
  UE_LOG(LogTemp,Display,TEXT("Valley spend %d MP %.1f tide %d"),K,Mana,Tide);
  return true;
 }
 void UpdateVitals(float Dt){
  HealthTrail=FMath::Max(HP,HealthTrail-(Hurt>0?0.f:Dt*52));
  NeedMana=FMath::Max(0.f,NeedMana-Dt);
  NeedTide=FMath::Max(0.f,NeedTide-Dt);
  TideFlash=FMath::Max(0.f,TideFlash-Dt);
  if(HP<=0)return;
  const float Rest=FMath::Max(Dt-RegenWait,0.f);
  RegenWait=FMath::Max(0.f,RegenWait-Dt);
  Mana=FMath::Min(MaxMana,Mana+Rest*ManaRate);
 }
 int Kills=0;
 int Items[6]={},Casting=-1;
 static constexpr int Slots=20,Stack=99;
 int Used()const{
  int n=0;for(int q:Items)n+=(q+Stack-1)/Stack;return n;
 }
 int Slot(int n,int& Amount)const{
  for(int k=0;k<6;k++){
   if(n*Stack<Items[k]){Amount=FMath::Min(Stack,Items[k]-Stack*n);return k;}
   n-=(Items[k]+Stack-1)/Stack;
  }
  Amount=0;return -1;
 }
 bool Fits(int Item,int Coins)const{
  int n=0;for(int k=0;k<6;k++){
   int q=Items[k]+(k==Item?1:0)+(k==5?Coins:0);
   n+=(q+Stack-1)/Stack;
  }
  return n<=Slots;
 }
 FVector2D Move=FVector2D::ZeroVector,Look=FVector2D::ZeroVector;
 float Pulse[6]={};
 int Bolts=0;
 float Stun=0;float Length=1,Left=0;
 bool Open=false;
 FSlateBrush Bag[12];
 TFunction<void(int)> Menu;
 FSlateBrush Icons[5];
 TArray<FMark> Marks;
 TArray<TStrongObjectPtr<UObject>> Keep;
 TFunction<void(int)> Trigger;
};
#include "ThumbControls.inl"
#include "Vitals.inl"
class SHud final: public SLeafWidget {
public:
 SLATE_BEGIN_ARGS(SHud){} SLATE_END_ARGS()
 TSharedPtr<FState> Data;
 void Construct(const FArguments&,TSharedPtr<FState> In){
  Data=In;SetVisibility(EVisibility::HitTestInvisible);ForceVolatile(true);
 }
 virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D::ZeroVector;}
 virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& L,int32 Z,const FWidgetStyle&,bool)const override{
  auto Size=G.GetLocalSize();
  auto box=[&](int Layer,float X,float Y,float W,float H,C Col,const FSlateBrush* B=nullptr){
   if(W<=0||H<=0)return;
   FSlateDrawElement::MakeBox(L,Z+Layer,G.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(FVector2f(X,Y))),B?B:FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Col);
  };
  auto text=[&](float X,float Y,float S,FString T){
   FSlateDrawElement::MakeText(L,Z+4,G.ToPaintGeometry(FVector2f(160,40),FSlateLayoutTransform(FVector2f(X,Y))),T,FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(9,int(S))),ESlateDrawEffect::None,C::White);
  };
  {
   float U=Size.Y*.13f;
   PaintVitals(G,L,Z,*Data);
   for(auto& M:Data->Marks){
    float a=M.P.X*Size.X-U*.42f,b=M.P.Y*Size.Y;
    if(M.Locked){
     box(0,a-.61*U,b-.61*U,2.08*U,.335*U,C(.01,.015,.025,.84));
     text(a-.54*U,b-.585*U,.149*U,FString::Printf(TEXT("%s  %d/%d"),Wildlife[M.Family].Name,M.Health,M.Max));
     float p=a+U*.42f,q=b-U*(.13f+.022f*FMath::Sin(Data->Time*5));
     box(0,a-4,b-4,U*.84f+8,U*.057f+8,C(1,.64,.1));
     for(int h=0;h<6;h++)box(1,p-(6-h)*U*.021f,q+h*U*.016f,2*(6-h)*U*.021f,U*.019f,C(1,.82,.22));
    }
    box(1,a-2,b-2,U*.84f+4,U*.057f+4,C(.01,.005,.018,.95));
    box(2,a,b,U*.84f*M.HP,U*.057f,M.Cold?Ice:C(.99,.083,.055));
   }
   if(Data->Stun>0){
    float x=Size.X*.5f,y=Size.Y-U*1.31f;
    box(0,x-U*1.45f,y-U*.38f,2.9f*U,.62f*U,C(.03,.014,.006,.92));
    box(2,x-U*1.35f,y+.08f*U,2.7f*U*Data->Stun/1.95f,.075f*U,Gold);
    text(x-U*.95f,y-U*.33f,.208f*U,FString::Printf(TEXT("STUN   %.1f s"),Data->Stun));
   }else if(Data->Casting>=0){
    int K=Data->Casting;
    float x=Size.X*.5f,y=Size.Y-U*1.31f;
    box(0,x-U*1.85f,y-U*.38f,3.7f*U,.63f*U,C(.004,.012,.026,.83));
    box(1,x-U*1.74f,y+.063f*U,3.48f*U,.085f*U,C(.075,.106,.139));
    float p=FMath::Clamp(1-Data->Left/Data->Length,0.f,1.f);
    if(K==0){
     for(int n=0;n<5;n++)box(2,x-U*1.74f+n*U*.71f,y+.208f*U,.64f*U,.058f*U,n<Data->Bolts?C(.75,.36,1):C(.1,.06,.16,.92));
    }
    box(2,x-U*1.74f,y+.063f*U,3.48f*U*p,.085f*U,K==0?Violet:K==1?Fire:Ice);
    box(3,x-U*1.74f+3.48f*U*p,y+.042f*U,.033f*U,.126f*U,C::White);
    box(2,x-U*1.2f,y-.37f*U,1.62f*U,.405f*U,C::White,&Data->Bag[9+K]);
    text(x+.62f*U,y-.316f*U,.186f*U,FString::Printf(TEXT("%.1f s"),Data->Left));
   }
   for(auto& A:Data->Pops){
    float t=A.Life/.94f,Fade=FMath::Clamp(4.f*(1-t),0.f,1.f);
    float a=Size.X*A.XY.X+A.Side*U*(.18f+.65f*t),b=Size.Y*A.XY.Y-U*(.39f+1.32f*t-.41f*t*t);
    auto Font=FCoreStyle::GetDefaultFontStyle("Bold",FMath::RoundToInt(U*.275f*A.Force*(1+.34f*FMath::Sin(FMath::Min(1.f,t*4.8f)*PI))));
    int I=0;
    for(auto O:{FVector2f(-1,-1),FVector2f(2,2),FVector2f(0,0)}){
     C Ink=I==2?A.Color:C(.009,.004,.019);Ink.A=Fade;
     FSlateDrawElement::MakeText(L,Z+5+I,G.ToPaintGeometry(FVector2f(U*2,U),FSlateLayoutTransform(FVector2f(a,b)+O)),A.Value,Font,ESlateDrawEffect::None,Ink);I++;
    }
   }
  }
  return Z+8;
 }
};

class SInventory final:public SLeafWidget {
public:
 SLATE_BEGIN_ARGS(SInventory){} SLATE_END_ARGS()
 TSharedPtr<FState> D;
 int Mode=0;float U=80;
 void Construct(const FArguments&,TSharedPtr<FState> In,int M,float Unit){
  D=In;Mode=M;U=Unit;ForceVolatile(true);
 }
 virtual FVector2D ComputeDesiredSize(float)const override{
  if(Mode==2)return FVector2D(U*11.96,U*6.25);
  return FVector2D(U*1.64,U*.82);
 }
 FReply PressItem(const FGeometry& G,const FPointerEvent& E){
  if(Mode!=2){if(D->Menu)D->Menu(Mode==0?6:7);}
  else{
   auto P=G.AbsoluteToLocal(E.GetScreenSpacePosition());
   int X=FMath::FloorToInt((P.X/U-.265)/2.30),Y=FMath::FloorToInt((P.Y/U-.98)/1.28);
   if(X>=0&&X<5&&Y>=0&&Y<4){
    int Amount=0,Item=D->Slot(X+Y*5,Amount);
    if(Item>=0&&D->Menu)D->Menu(Item);
   }else if(D->Menu&&P.X>U*10.7&&P.Y<U*.98)D->Menu(6);
  }
  return FReply::Handled();
 }
 virtual FReply OnTouchStarted(const FGeometry& G,const FPointerEvent& E)override{return PressItem(G,E);}
 virtual FReply OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)override{return PressItem(G,E);}
 virtual FReply OnTouchEnded(const FGeometry&,const FPointerEvent&)override{return FReply::Handled();}
 virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& L,int32 Z,const FWidgetStyle&,bool)const override{
  auto Q=[&](float X,float Y,float A,float B,int Id,C Col){
   FSlateDrawElement::MakeBox(L,Z+(Id<0?0:1),G.ToPaintGeometry(FVector2f(U*A,U*B),FSlateLayoutTransform(FVector2f(U*X,U*Y))),Id<0?FCoreStyle::Get().GetBrush("WhiteBrush"):&D->Bag[Id],ESlateDrawEffect::None,Col);
  };
  auto Num=[&](float X,float Y,FString T,C Col){
   FSlateDrawElement::MakeText(L,Z+3,G.ToPaintGeometry(FVector2f(U*1.3,U*.4),FSlateLayoutTransform(FVector2f(U*X,U*Y))),T,FCoreStyle::GetDefaultFontStyle("Bold",FMath::RoundToInt(.175*U)),ESlateDrawEffect::None,Col);
  };
  if(Mode!=2)Q(0,0,1.64,.82,6+Mode,C::White);
  else{
   Q(0,0,11.96,6.25,-1,C(.006,.016,.024,.98));Q(0,0,11.96,.032,-1,C(.86,.62,.26));
   Q(4.2,.045,3.55,.86,8,C::White);Num(11.27,.275,TEXT("X"),Gold);
   Num(.41,.285,FString::Printf(TEXT("%02d / 20"),D->Used()),C(.91,.83,.55));
   for(int n=0;n<20;n++){
    float X=.265+(n%5)*2.30,Y=.98+(n/5)*1.28;
    int Amount=0,i=D->Slot(n,Amount);
    if(i>=0){
     Q(X,Y,2.2,1.1,i,C::White);
     Num(X+1.19,Y+.687,FString::Printf(TEXT("x %d"),Amount),C(.84,1,.87));
    }else{
     Q(X,Y,2.2,1.1,-1,C(.046,.111,.135));
     Q(X+.018,Y+.018,2.164,1.064,-1,C(.013,.036,.048));
     Num(X+.965,Y+.4f,FString::Printf(TEXT("%02d"),n+1),C(.12,.24,.26));
    }
   }
  }
  return Z+4;
 }
};
class FValley: public FDefaultGameModuleImpl {
 UWorld* W=nullptr;
 APlayerController* PC=nullptr;
 APawn* P=nullptr;
 TSharedPtr<FState> S;
 TSharedPtr<SOverlay> Panel;
 TSharedPtr<SThumbControls> Controls;
 TWeakObjectPtr<AActor> JumpRing;
 TWeakObjectPtr<ACharacter> JumpCharacter;
 float NextJump=0;
 void ReadControls(){
  if(S->HP<=0||S->Open)Controls->Clear();
  if(!S->Look.IsNearlyZero()){
   auto R=PC->GetControlRotation().GetNormalized();
   R.Yaw+=S->Look.X*158.;
   R.Pitch=FMath::Clamp(R.Pitch-S->Look.Y*112.,-72.,55.);
   PC->SetControlRotation(R);S->Look=FVector2D::ZeroVector;
  }
  bool Allow=!S->Open&&S->HP>0&&S->Stun<=0&&S->Casting!=0;
  if(auto* Ch=::Cast<ACharacter>(P)){
   if(Ch!=JumpCharacter.Get()){
    JumpCharacter=Ch;Ch->JumpMaxCount=2;Ch->JumpMaxHoldTime=0;
    Ch->GetCharacterMovement()->AirControl=.52f;
    S->JumpCount=0;NextJump=0;
   }
   // Each press produces one jump request. Never re-trigger from a held finger.
   if(!Allow)S->JumpPresses=0;
   if(S->JumpPresses>0&&S->Time>=NextJump){
    --S->JumpPresses;
    Ch->StopJumping();
    if(Ch->CanJump()){Ch->Jump();NextJump=S->Time+.105f;}
   }
  }
  if(!Allow||S->Move.IsNearlyZero())return;
  const V F=FRotator(0,PC->GetControlRotation().Yaw,0).Vector();
  V Dir=F*(-S->Move.Y)+V::CrossProduct(Up,F)*S->Move.X;
  P->AddMovementInput(Dir.GetSafeNormal(),float(Dir.Size()));
 }
 TArray<FEnemy> Enemies;
 TArray<FShot> Shots;
 TWeakObjectPtr<AActor> Heal,Shield;
 V Spawn;
 float HealTime=0,Protect=0,Dead=0,Peace=0;
 TMap<FString,UObject*> Assets;
 FDelegateHandle Handle,InputHandle;
 void InputTick(UWorld* World,ELevelTick,float){
  if(World==W&&S&&Controls&&IsValid(PC)&&IsValid(P)&&PC->GetPawn()==P)ReadControls();
 }
 void UpdateJump(){
  auto* Ch=JumpCharacter.Get();if(!Ch||Ch!=P)return;
  const int CountNow=Ch->JumpCurrentCount;
  if(CountNow!=S->JumpCount){
   UE_LOG(LogTemp,Display,TEXT("Valley jump %d height %.1f speed %.1f"),CountNow,Ch->GetActorLocation().Z,Ch->GetVelocity().Z);
   if(CountNow==2){
    Destroy(JumpRing);
    JumpRing=Ring(Ch->GetActorLocation()-Up*89,Jade,1.8f,.34f);
    Sound(0,.30f);
   }
   S->JumpCount=CountNow;
  }
  if(auto* A=JumpRing.Get()){
   const float T=1-FMath::Clamp(A->GetLifeSpan()/.34f,0.f,1.f);
   A->SetActorScale3D(V(1+T*.85f));A->SetActorRotation(FRotator(0,45*T,0));
  }
 }
 float Shake=0,LastCue=-1; int Count=0;
 TWeakObjectPtr<UCameraComponent> Camera;
 USoundWave* Cues[17]={};
 void Sound(int Id,float Vol=1){
  if(Cues[Id])UGameplayStatics::PlaySound2D(W,Cues[Id],Vol,.965f+.07f*FMath::FRand());
 }
 void Popup(V Pos,FString Text,C Col,float Power,bool Self=false){
  FVector2D XY,Size;W->GetGameViewport()->GetViewportSize(Size);
  if(Self)XY=FVector2D(.535f,.47f);
  else if(!PC->ProjectWorldLocationToScreen(Pos,XY))return;
  else XY/=Size;
  XY.X=FMath::Clamp(XY.X,.12,.87);XY.Y=FMath::Clamp(XY.Y,.24,.84);
  float Side=++Count%2?1:-1;
  for(auto& Prev:S->Pops)if(Prev.Side==Side&&Prev.Life<.42f&&FMath::Abs(Prev.XY.X-XY.X)<.08f)XY.Y+=.052f;
  if(S->Pops.Num()>=14)S->Pops.RemoveAt(0);
  S->Pops.Add({XY,Text,Col,0,Side,Power});
 }
 void Feedback(float Dt){
  for(int j=S->Pops.Num()-1;j>=0;--j)if((S->Pops[j].Life+=Dt)>.94f)S->Pops.RemoveAtSwap(j);
  if(Shake>0&&Camera.IsValid()){
   Camera->ClearAdditiveOffset();
   Shake=FMath::Max(0.f,Shake-Dt*5.8f);
   float f=S->Time*119;
   if(Shake>0)Camera->AddAdditiveOffset(FTransform(FRotator(Shake*.68*FMath::Sin(f),Shake*.35*FMath::Cos(f*.7),Shake*.23*FMath::Cos(f)),V(0,Shake*FMath::Cos(f),Shake*1.65*FMath::Sin(f))),-Shake*.52f);
  }
 }
 template<class T>T* Load(const FString& Name){
  if(auto It=Assets.Find(Name))return Cast<T>(*It);
  FString Path=Name+TEXT(".")+FPaths::GetCleanFilename(Name);
  T* Obj=LoadObject<T>(nullptr,*Path);
  if(Obj){S->Keep.Emplace(Obj);Assets.Add(Name,Obj);}
  else UE_LOG(LogTemp,Error,TEXT("Valley missing %s"),*Name);
  return Obj;
 }
 AActor* Root(V Pos){
  AActor* A=W->SpawnActor<AActor>();
  auto* B=NewObject<USceneComponent>(A);
  A->SetRootComponent(B);B->RegisterComponent();A->SetActorLocation(Pos);return A;
 }
 UStaticMeshComponent* Part(AActor* A,const TCHAR* Shape,V Offset,V Scale,C Hue,const TCHAR* Mat=TEXT("Beast"),FRotator Rot=FRotator::ZeroRotator){
  auto* B=NewObject<UStaticMeshComponent>(A);
  B->SetCollisionEnabled(ECollisionEnabled::NoCollision);B->SetCastShadow(false);
  B->SetStaticMesh(Load<UStaticMesh>(FString(TEXT("/Engine/BasicShapes/"))+Shape));
  B->SetupAttachment(A->GetRootComponent());B->SetRelativeLocationAndRotation(Offset,Rot);B->SetRelativeScale3D(Scale);
  auto* Parent=Load<UMaterialInterface>(FString(TEXT("/Game/SpellArt/M_"))+Mat);
  if(Parent){auto* D=UMaterialInstanceDynamic::Create(Parent,B);D->SetVectorParameterValue(TEXT("Tint"),Hue);B->SetMaterial(0,D);}
  B->RegisterComponent();return B;
 }
 V FloorAt(V At){
  FHitResult H;FCollisionQueryParams Params;Params.AddIgnoredActor(P);
  if(W->LineTraceSingleByChannel(H,At+Up*550,At-Up*2400,ECC_Visibility,Params))return H.ImpactPoint;
  return At;
 }
 AActor* Ring(V At,C Hue,float Size,float Seconds){
  auto* A=Root(At+Up*6);Part(A,TEXT("Plane"),V::ZeroVector,V(Size,Size,1),Hue,TEXT("Rune"));
  if(Seconds>0)A->SetLifeSpan(Seconds);
  return A;
 }
 void Destroy(TWeakObjectPtr<AActor>& Obj){if(Obj.IsValid())Obj->Destroy();Obj.Reset();}
 static FString FxName(int Type,int Phase){
  if(!Type)return TEXT("/Game/ArcaneMissiles/Systems/NS_ArcaneMissiles");
  FString N=Type==1?TEXT("Emberbolt"):TEXT("Frostbolt");
  return TEXT("/Game/")+N+TEXT("/Systems/NS_")+N+TEXT("_")+(Phase==0?TEXT("Cast"):Phase==1?TEXT("Flight"):TEXT("Impact"));
 }
 UNiagaraComponent* Fx(int Type,int Phase,V At,V Delta){
  auto* System=Load<UNiagaraSystem>(FxName(Type,Phase));if(!System)return nullptr;
  auto* N=UNiagaraFunctionLibrary::SpawnSystemAtLocation(W,System,At,Delta.Rotation(),V(1),true,false,ENCPoolMethod::None,false);
  if(N){
   if(!Type){N->SetVariableVec3(TEXT("User.AimOffset"),V(Delta.Size(),0,0));N->SetVariableFloat(TEXT("User.FlightSeconds"),.68f);N->SetVariableFloat(TEXT("User.ArcSpread"),160);}
   N->Activate(true);
  }
  return N;
 }
 struct FLamp {
  TWeakObjectPtr<UPointLightComponent> Source;
  float Left=0,Power=0;
 } Lamps[2];
 C LightColor(int K){return K==0?C(.57,.14,1):K==1?C(1,.21,.038):K==2?C(.08,.56,1):K==3?C(.1,1,.44):C(1,.68,.21);}
 void Light(int Id,V Where,int Kind,float Brightness,float Radius){
  Brightness*=1.65f;Radius*=1.57f;
  auto& L=Lamps[Id];if(!L.Source.IsValid()){
   auto* A=Root(Where);auto* B=NewObject<UPointLightComponent>(A);B->SetupAttachment(A->GetRootComponent());B->SetMobility(EComponentMobility::Movable);
   B->SetCastShadows(false);B->SetUseInverseSquaredFalloff(false);B->SetLightFalloffExponent(2);B->SetSourceRadius(13);B->RegisterComponent();L.Source=B;
  }
  L.Source->SetWorldLocation(Where);
  L.Source->SetAttenuationRadius(Radius);L.Source->SetLightColor(LightColor(Kind),false);L.Source->SetIntensity(Brightness);
  L.Power=Brightness;L.Left=Id?.2f:.058f;
 }
 void Illuminate(float Dt){
  for(int i=0;i<2;i++){
   auto& L=Lamps[i];if(!L.Source.IsValid()||L.Left<=0)continue;
   L.Left-=Dt;
   float t=.20f-L.Left;
   float Gain=i==0?1.f:t<.02f?t/.02f:t<.08f?1-(t-.02f)*5.f:(.20f-t)/.12f*.7f;
   L.Source->SetIntensity(L.Left<=0?0:L.Power*Gain);
  }
 }
 void Burst(V Pos,int Kind){
  Light(1,Pos+Up*48,Kind,Kind==1?16:Kind==2?12:9,Kind==1?345:290);
 }
 void FreezeMob(FEnemy& E,float Seconds){
  E.Chill=Seconds;E.Windup=0;Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;Destroy(E.Shell);
  auto* A=Root(E.Pos);E.Shell=A;
  float R=E.Type>=6?1.45f:E.Type==2?1.26f:1.f;
  Part(A,TEXT("Sphere"),V(0),V(1.53,1.56,2.22)*R,Ice,TEXT("Frost_Shell"));
  for(int j=0;j<5;j++)Part(A,TEXT("Cone"),V(57*FMath::Cos(j*1.257),57*FMath::Sin(j*1.257),-38)*R,V(.27,.24,.9+.23*(j%3))*R,C(.16,.7,1.1),TEXT("Beast"),FRotator(-24,j*72,0));
  Ring(FloorAt(E.Pos),Ice,2.9f*R,Seconds);
  UE_LOG(LogTemp,Display,TEXT("Valley frozen %.2fs"),Seconds);
 }
 void Ignite(FEnemy& E){
  E.Burn=3.25;E.FireTick=1;
  if(!E.Flame.IsValid()){
   auto* A=Root(E.Pos);E.Flame=A;float R=E.Type>=6?1.32f:1.f;
   for(int j=0;j<4;j++)Part(A,TEXT("Plane"),V(30*FMath::Cos(j*1.57),(j-1.5)*27,40+(j%2)*29)*R,V(1.38-j*.09,.79,1)*R,C(1.25,.98,.71),TEXT("Burning_Embers"),FRotator(90,0,0));
  }
  UE_LOG(LogTemp,Display,TEXT("Valley burn applied"));
 }
 void Status(FEnemy& E,float Dt){
  if(E.Flame.IsValid()){
   E.Burn-=Dt;E.FireTick-=Dt;
   if(E.Burn<=0)Destroy(E.Flame);
   else{
    E.Flame->SetActorLocationAndRotation(E.Pos,FRotator(0,PC->GetControlRotation().Yaw,0));
    E.Flame->SetActorScale3D(V(E.Chill>0?.26:1.0));
    if(E.FireTick<=0){E.FireTick+=1;E.HP-=12;Popup(E.Pos+Up*80,TEXT("12"),C(1,.35,.05),.8);
     UE_LOG(LogTemp,Display,TEXT("Valley burn tick %.0f"),E.HP);
     if(E.HP<=0)Defeat(E);
    }
   }
  }
  if(E.Shell.IsValid()&&E.Chill<=0){Fx(2,2,E.Pos,Up);Destroy(E.Shell);}
 }
 UStaticMesh* Animals[UE_ARRAY_COUNT(Wildlife)]{};
 void LoadWildlife(){
  int Loaded=0;
  for(int k=0;k<int(UE_ARRAY_COUNT(Wildlife));++k){
   Animals[k]=Load<UStaticMesh>(FString(TEXT("/Game/Wildlife/SM_"))+Wildlife[k].Name);
   if(Animals[k]&&Animals[k]->GetMaterial(0))++Loaded;
  }
  UE_LOG(LogTemp,Display,TEXT("Valley wildlife %d species loaded"),Loaded);
 }
 void Model(FEnemy& E){
  const auto& Kind=Wildlife[E.Type];
  AActor* A=Root(E.Pos);E.Body=A;
  auto* B=NewObject<UStaticMeshComponent>(A);
  B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  B->SetCastShadow(false);
  B->SetupAttachment(A->GetRootComponent());
  B->SetStaticMesh(Animals[E.Type]);
  B->SetRelativeLocation(Kind.Flying?V::ZeroVector:-Up*Kind.PivotZ);
  E.Skin=B->CreateDynamicMaterialInstance(0);
  B->RegisterComponent();
  E.Phase=FMath::FRand();E.Frame=0;E.Clip=-1;E.Blend=1;E.Recovery=0;
 }
 // Four 32-frame strips per animal. Only sample a second pose during transitions.
 void Animate(FEnemy& E,float Dt,bool Moving,bool Charging,float WindTime){
  auto* Skin=E.Skin.Get();
  if(!Skin)return;
  Skin->SetScalarParameterValue(TEXT("Hit"),FMath::Clamp(E.Flash*3.4f,0.f,.62f));
  if(E.Chill>0)return;
  const auto& Kind=Wildlife[E.Type];
  const bool Sprint=Charging&&E.Ram<.01f;
  const bool Strike=E.Windup>0||Charging||E.Recovery>0;
  const int Next=Sprint?3:Strike?2:Moving?1:0;
  if(Next!=E.Clip){
   if(E.Clip>=0){
    Skin->SetScalarParameterValue(TEXT("Previous"),E.Frame);
    E.Blend=0;
    if(!Kind.Flying||Next==2)E.Phase=0;
   }
   E.Clip=Next;
  }
  if(Next==2){
   if(Charging)E.Phase=.4f*FMath::Clamp(1.f-E.Ram/1.01f,0.f,1.f);
   else if(E.Windup>0)E.Phase=.52f*FMath::Clamp(1.f-E.Windup/WindTime,0.f,1.f);
   else E.Phase=1.f-.48f*FMath::Clamp(E.Recovery/.28f,0.f,1.f);
  }else{
   const float Rate=Sprint?3.21f:Moving?Kind.MoveHz:Kind.IdleHz;
   E.Phase=FMath::Frac(E.Phase+Rate*Dt);
  }
  E.Recovery=FMath::Max(0.f,E.Recovery-Dt);
  E.Frame=32.f*Next+31.f*E.Phase;
  Skin->SetScalarParameterValue(TEXT("Frame"),E.Frame);
  if(E.Blend<1){
   E.Blend=FMath::Min(1.f,E.Blend+Dt*9.f);
   Skin->SetScalarParameterValue(TEXT("Blend"),E.Blend);
  }
 }
 struct FSkill {
  float Range,CastTime,Cooldown,Speed,Radius,Hit,Arc;
  C Hue;
  const TCHAR* Name;
 };
 // A zero projectile speed identifies contact attacks.
 const FSkill& Skill(int K)const{
  static const FSkill Styles[]={
   {1200,.81f,3.5f,1510,126,10,42,Violet,TEXT("StarPulse")},
   {1340,1.05f,3.8f,1290,156,12,97,Jade,TEXT("SpiritLeaf")},
   {890,1.32f,4.8f,902,211,19,265,Fire,TEXT("MagmaRock")},
   {790,.95f,3.7f,1020,171,9,143,C(.61f,2.8f,.15f),TEXT("SporeBurst")},
   {165,.54f,2.3f,0,164,14,0,Fire,TEXT("Bite")},
   {1390,1.09f,4.2f,1720,180,15,24,Ice,TEXT("FrostLance")},
   {665,.84f,3.4f,1360,142,10,18,C(.36f,.76f,3.1f),TEXT("EchoHowl")},
   {197,.83f,2.7f,0,242,15,0,Fire,TEXT("Tusk")},
   {1120,.97f,3.6f,1470,155,13,85,Gold,TEXT("SunPetal")},
   {224,1.08f,3.1f,0,269,19,0,Fire,TEXT("Claw")}
  };
  return Styles[K];
 }
 float NextVolley=0;
 void Seed(){
  FRandomStream R(FMath::Rand());
  int Packs=0,RangedCount=0;
  auto Pack=[&](float X,float Y,int Lead,bool Branch,bool Start){
   const int Size=R.RandRange(2,5);
   const float Side=R.RandRange(0,1)?1:-1;
   const float Rotate=R.FRandRange(-.48f,.48f);
   for(int j=0;j<Size;j++){
    int K=j==0?Lead:Start&&j==1?0:j==1?R.RandRange(0,1)?5:0:R.RandRange(0,9);
    float Angle=Rotate+2*PI*j/Size;
    float A=R.FRandRange(2.35f,3.7f)*FMath::Cos(Angle);
    float B=Side*3.55f+2.7f*FMath::Sin(Angle);
    float x=Branch?X+B:X+A,y=Branch?Y+A:Y+B;
    if(Start){x=X+j*1.97f;y=Y+(j%2?-1.8f:1.55f);}
    FEnemy E;E.Pack=Packs;E.Home=E.Pos=V(x*100,y*100,Spawn.Z);E.Type=K;
    static constexpr float Health[]={220,260,480,200,340,320,200,300,400,500};
    E.HP=E.Max=Health[K];E.Attack=R.FRandRange(.54f,1.3f)+j*.56f;
    Enemies.Add(E);if(Skill(K).Speed>0)++RangedCount;
   }
   ++Packs;
  };
  for(int i=-10;i<=37;i++){
   float x=-587+i*39+(i?R.FRandRange(-4.f,4.f):0);
   float y=115*FMath::Sin(.005*x)+55*FMath::Cos(.009*x);
   Pack(x,y,i==0?6:(i+16)%10,false,i==0);
  }
  for(int i=0;i<3;i++){
   float y=8+i*29+R.FRandRange(-3.f,3.f);
   Pack(-560+.64*(y+21)+9*FMath::Sin(.034*(y+21)),y,R.RandRange(0,9),true,false);
  }
  UE_LOG(LogTemp,Display,TEXT("Valley packs %d ranged %d total %d"),Packs,RangedCount,Enemies.Num());
 }
 void AlertPack(FEnemy& Lead){
  if(Lead.Alert||Lead.Returning)return;
  Lead.Alert=true;
  for(auto& Mate:Enemies)if(Mate.Pack==Lead.Pack&&!Mate.Returning&&Mate.HP>0&&Mate.Body.IsValid())Mate.Alert=true;
 }
 struct FLoot { V Pos;int Kind;float Age;TWeakObjectPtr<AActor> Body; };
 TArray<FLoot> Drops;
 TSharedPtr<SInventory> Window,Pickup;
 TWeakObjectPtr<AActor> Wind;
 int Empower=0;
 FString BagPath()const{return FPaths::ProjectSavedDir()/TEXT("SaveGames/ValleyBag.txt");}
 void Save(){
  FString Text;
  for(int N:S->Items)Text+=FString::FromInt(N)+TEXT(" ");
  IFileManager::Get().MakeDirectory(*FPaths::GetPath(BagPath()),true);
  bool Ok=FFileHelper::SaveStringToFile(Text,*BagPath());
  UE_LOG(LogTemp,Display,TEXT("Valley bag save %d %s"),Ok,*Text);
 }
 void Restore(){
  FString Text;
  if(FFileHelper::LoadFileToString(Text,*BagPath())){
   TArray<FString> List;Text.ParseIntoArrayWS(List);
   if(List.Num()==6)for(int i=0;i<6;i++)S->Items[i]=FMath::Clamp(FCString::Atoi(*List[i]),0,99999);
   UE_LOG(LogTemp,Display,TEXT("Valley bag loaded %s"),*Text);
  }
 }
 void Drop(FEnemy& E){
  int Type=E.Type>=6?(E.Type==6?0:E.Type==7?3:E.Type==8?4:2):E.Type==0?0:E.Type==1?1:E.Type==2?2:E.Type==3?0:E.Type==4?3:4;
  V X=FloorAt(E.Pos);auto* A=Ring(X,Gold*.55,1.18f,0);
  C Hue=Type==0?Jade:Type==1?Violet:Type==2?Gold:Type==3?Fire:Ice;
  Part(A,TEXT("Cube"),V(0,0,45),V(.233),Hue,TEXT("Flare"),FRotator(40,15,45));
  Part(A,TEXT("Cylinder"),V(0,0,68),V(.033,.033,1.28),Hue*.57,TEXT("Flare"));
  Drops.Add({X,Type,0,A});
  UE_LOG(LogTemp,Display,TEXT("Valley drop %d"),Type);
 }
 void LootTick(V Loc,float Dt,bool Manual=false){
  bool Can=false,Got=false;
  for(int j=Drops.Num()-1;j>=0;j--){
   auto& D=Drops[j];D.Age+=Dt;
   if(D.Age>120||!D.Body.IsValid()){Destroy(D.Body);Drops.RemoveAtSwap(j);continue;}
   double Dist=V::Dist2D(Loc,D.Pos);
   if(Dist<2300)D.Body->SetActorRotation(FRotator(0,D.Age*93,0));
   if(Dist>480||FMath::Abs(Loc.Z-D.Pos.Z)>330)continue;
   if(Manual||(Dist<153&&D.Age>.65f)){
    if(!S->Fits(D.Kind,1)){Can=true;if(Manual)Popup(Loc,TEXT("BAG FULL"),Gold,1,true);continue;}
    S->Items[D.Kind]++;S->Items[5]++;Got=true;
    UE_LOG(LogTemp,Display,TEXT("Valley picked %d"),D.Kind);
    Destroy(D.Body);Drops.RemoveAtSwap(j);
   }else Can=true;
  }
  Pickup->SetVisibility(Can&&!S->Open?EVisibility::Visible:EVisibility::Collapsed);
  if(Got){Sound(3,.48);Save();Popup(Loc,TEXT("+ LOOT"),C(1,.83,.24),.92,true);}
 }
 void Menu(int Action){
  if(!P||Dead>0||S->Stun>0)return;
  if(Action==6){
   if(S->Casting>=0)return;
   Controls->Clear();S->Open=!S->Open;
   Window->SetVisibility(S->Open?EVisibility::Visible:EVisibility::Collapsed);
   Pickup->SetVisibility(EVisibility::Collapsed);
   UE_LOG(LogTemp,Display,TEXT("Valley bag open %d"),S->Open);return;
  }
  if(Action==7){LootTick(P->GetActorLocation(),0,true);return;}
  if(Action<0||Action>=6||S->Items[Action]<1)return;
  if(Action==0){
   if(S->HP>=100)return;
   S->HP=FMath::Min(100.f,S->HP+45);Sound(3);
  }else if(Action==1){for(float& T:S->CD)T=0;Sound(0);}
  else if(Action==2){S->CD[4]=0;Cast(4);}
  else if(Action==3){Empower=3;Sound(1);}
  else if(Action==4){
   for(auto& E:Enemies)if(E.Body.IsValid()&&V::Dist2D(E.Pos,P->GetActorLocation())<1450){
    FreezeMob(E,4);
   }
   Sound(2);
  }else{if(S->Items[5]<3||!S->Fits(0,-3))return;S->Items[5]-=2;S->Items[0]++;Sound(10);}
  S->Items[Action]--;Save();
 }
 UAnimSequence* Gestures[5]={};
 TWeakObjectPtr<AActor> Charge,Offhand;
 V Palm(bool Left=false){
  if(auto* Ch=::Cast<ACharacter>(P)){
   auto* Mesh=Ch->GetMesh();
   if(Mesh&&Mesh->DoesSocketExist(TEXT("hand_r")))
    return Mesh->GetSocketLocation(Left?TEXT("hand_l"):TEXT("hand_r"))+P->GetActorForwardVector()*14+Up*7;
  }
  return P->GetActorLocation()+P->GetActorForwardVector()*65+Up*38;
 }
 void Gesture(int K,float Rate){
  if(auto* Ch=::Cast<ACharacter>(P)){
   auto* Mesh=Ch->GetMesh();
   auto* Anim=Mesh?Mesh->GetAnimInstance():nullptr;
   if(Anim&&Gestures[K]){
    auto* Seq=Anim->PlaySlotAnimationAsDynamicMontage(Gestures[K],TEXT("DefaultSlot"),.075f,.12f,Rate,1);
    if(K==0)ArcPose=Seq;
    UE_LOG(LogTemp,Display,TEXT("Valley gesture %d active %d rate %.2f"),K,Seq?1:0,Rate);
   }
  }
 }
 // Arcane is one continuous channel. Do not queue damage for shots
 // the player has not yet fired if a charge or death interrupts the spell.
 static constexpr float FirstBolt=.65f,BoltGap=.32f;
 static constexpr int BoltCount=5;
 static constexpr float ArcDuration=FirstBolt+(BoltCount-1)*BoltGap;
 TWeakObjectPtr<APlayerController> ChannelOwner;
 TWeakObjectPtr<UAnimMontage> ArcPose;
 TWeakObjectPtr<UNiagaraComponent> ArcFx;
 V ArcOrigin=V::ZeroVector,ArcAim=V::ZeroVector;
 int ArcTarget=-1;
 float ArcBonus=1,Drift=0;
 void ReleaseChannel(){
  if(auto* Owner=ChannelOwner.Get())Owner->SetIgnoreMoveInput(false);
  ChannelOwner.Reset();
 }
 void FinishCast(bool Aborted){
  // A knockdown before the first projectile returns the reservation.
  if(Aborted&&(S->Casting==1||(S->Casting==0&&S->Bolts==0))){
   S->Mana=FMath::Min(MaxMana,S->Mana+ManaCost[S->Casting]);
   S->AddTide(TideCost[S->Casting]);
  }
  if(S->Casting==0){
   UE_LOG(LogTemp,Display,TEXT("Valley arc end bolts %d cancelled %d drift_cm %.3f move %.2f"),S->Bolts,Aborted,Drift,S->Move.Size());
   ReleaseChannel();
   if(Aborted&&ArcFx.IsValid())ArcFx->Deactivate();
   if(ArcPose.IsValid())if(auto* Ch=::Cast<ACharacter>(P))if(auto* Anim=Ch->GetMesh()->GetAnimInstance()){
    if(Aborted)Anim->Montage_Stop(.08f,ArcPose.Get());
    else Anim->Montage_SetPlayRate(ArcPose.Get(),1.f);
   }
   ArcPose.Reset();ArcFx.Reset();
  }
  S->Casting=-1;S->Left=0;Destroy(Wind);Destroy(Charge);Destroy(Offhand);
 }
 void LaunchBolt(){
  if(Enemies.IsValidIndex(ArcTarget)&&Enemies[ArcTarget].HP>0)ArcAim=Enemies[ArcTarget].Pos;
  Shots.Add(FShot{0,ArcTarget,Palm(),ArcAim,0,.73f,nullptr,nullptr,ArcBonus});
  ++S->Bolts;
  UE_LOG(LogTemp,Display,TEXT("Valley arc bolt %d t %.3f"),S->Bolts,S->Length-S->Left);
 }
 void BeginCast(int K){
  if(S->Open||S->Stun>0||Dead>0||!IsValid(P)||S->CD[K]>0)return;
  if(K<2&&S->Casting>=0)return;
  if(K==0)if(auto* Ch=::Cast<ACharacter>(P))if(!Ch->GetCharacterMovement()->IsMovingOnGround())return;
  if(!S->PaySpell(K))return;
  if(K>=2){if(S->Casting<0)Gesture(K,K==2?2.45f:1.65f);Cast(K);return;}
  if(K==0){
   if(auto* Ch=::Cast<ACharacter>(P)){
    Ch->StopJumping();
    Ch->GetCharacterMovement()->StopMovementImmediately();
   }
   S->JumpPresses=0;
   PC->SetIgnoreMoveInput(true);ChannelOwner=PC;P->ConsumeMovementInputVector();
   ArcOrigin=P->GetActorLocation();S->Bolts=0;Drift=0;
  }
  SelectTarget();S->Casting=K;S->Length=K==0?ArcDuration:.95f;S->Left=S->Length;
  C Hue=K==0?Violet:Fire;
  Gesture(K,(22.f/30.f)/(K==0?FirstBolt:S->Length));
  Wind=Ring(FloorAt(P->GetActorLocation()),Hue,2.55,0);
  AActor* Focus=Root(Palm());Charge=Focus;
  Part(Focus,TEXT("Plane"),V(0),V(1.54,1.54,1),Hue,TEXT("Corona"),FRotator(90,0,0));
  Part(Focus,TEXT("Sphere"),V(0),V(.22),Hue,TEXT("Flare"));
  Part(Focus,TEXT("Sphere"),V(0),V(.65),Hue*.55f,TEXT("Bloom"));
  Part(Focus,TEXT("Plane"),V(0),V(.87,.87,1),Hue,TEXT("Rune"),FRotator(90,0,0));
  for(int j=0;j<3;j++){
   V Offset(0,30*FMath::Cos(j*2.094),30*FMath::Sin(j*2.094));
   Part(Focus,TEXT("Cube"),Offset,V(.045,.045,.086),Hue,TEXT("Flare"),FRotator(38,0,j*120));
  }
  Focus->SetActorScale3D(V(.14));
  auto* Support=Root(Palm(true));Offhand=Support;
  Part(Support,TEXT("Sphere"),V(0),V(.17),Hue*.68f,TEXT("Flare"));
  Part(Support,TEXT("Plane"),V(0),V(.84,.84,1),Hue,TEXT("Corona"),FRotator(90,0,0));
  Sound(15+K,.78f);
  UE_LOG(LogTemp,Display,TEXT("Valley channel %d %.2f"),K,S->Left);
 }
 void Channel(V Loc,float Dt){
  if(S->Casting<0)return;
  if(Dead>0||S->Stun>0){FinishCast(true);return;}
  if(S->Casting==0){
   Drift=FMath::Max(Drift,float(V::Dist2D(Loc,ArcOrigin)));
   P->ConsumeMovementInputVector();
  }
  float Phase=1-S->Left/S->Length;
  V Aim=Locked>=0?Enemies[Locked].Pos-Loc:PC->GetControlRotation().Vector();
  FRotator Face=Aim.GetSafeNormal2D().Rotation();
  P->SetActorRotation(FMath::RInterpTo(P->GetActorRotation(),Face,Dt,15));
  if(Charge.IsValid()){
   Charge->SetActorLocationAndRotation(Palm(),FRotator(0,Face.Yaw,Phase*415));
   Charge->SetActorScale3D(V(.21+.89*FMath::Sqrt(Phase)+.055*FMath::Sin(Phase*18)));
  }
  if(Offhand.IsValid()){
   Offhand->SetActorLocationAndRotation(Palm(true),FRotator(0,Face.Yaw,-312*Phase));
   Offhand->SetActorScale3D(V(.36+.62*FMath::Sin(PI*Phase)));
  }
  Light(0,Palm()+Up*12,S->Casting,1.5f+3.2f*Phase,184);
  S->Left=FMath::Max(0.f,S->Left-Dt);
  if(Wind.IsValid()){
   Wind->SetActorLocation(Loc-Up*83);
   Wind->SetActorScale3D(V(1.1f-.48f*S->Left/S->Length));
  }
  if(S->Casting==0){
   const float Elapsed=S->Length-S->Left;
   if(!S->Bolts&&Elapsed>=FirstBolt)Cast(0);
   if(S->Bolts>0&&S->Bolts<BoltCount&&Elapsed>=FirstBolt+S->Bolts*BoltGap)LaunchBolt();
   if(S->Bolts==BoltCount)FinishCast(false);
  }else if(S->Left<=0){
   const int K=S->Casting;FinishCast(false);Cast(K);
  }
 }
 int Locked=INDEX_NONE;
 UAnimSequence* React[3]={};
 void SelectTarget(){
  V Pos=P->GetActorLocation(),Facing=PC->GetControlRotation().Vector().GetSafeNormal2D();
  int Next=INDEX_NONE;double Best=1e9;
  if(Dead<=0)for(int i=0;i<Enemies.Num();i++){
   const auto& E=Enemies[i];
   if(E.HP<=0||!E.Body.IsValid())continue;
   V D=E.Pos-Pos;double Len=D.Size(),Cos=V::DotProduct(Facing,D.GetSafeNormal2D());
   if(Len>2400||(!E.Alert&&Cos<.12&&Len>520))continue;
   double Cost=Len+FMath::Min(Len,680.)*(1-Cos)*.72-(E.Alert?430.:0.)-(E.Windup>0?235.:0.)-(Locked==i?350.:0.);
   if(Cost<Best){Best=Cost;Next=i;}
  }
  if(Next!=Locked){Locked=Next;UE_LOG(LogTemp,Display,TEXT("Valley lock %d"),Locked);}
 }
 UAnimSequence* Fall=nullptr;
 TWeakObjectPtr<AActor> Stars;
 float Resist=0,NextRam=0;
 void Block(V Source){
  V Pos=P->GetActorLocation(),N=(Source-Pos).GetSafeNormal();
  if(N.IsNearlyZero())N=P->GetActorForwardVector();
  V Spot=Pos+N*131;
  AActor* A=Root(Spot);A->SetLifeSpan(.23f);A->SetActorRotation(N.Rotation());
  Part(A,TEXT("Plane"),V(0),V(1.43,1.43,1),Gold,TEXT("Rune"),FRotator(90,0,0));
  Halo(Spot,N,Gold,2.43f);
  Part(A,TEXT("Sphere"),V(0),V(.2,.78,.78),Gold*.76f,TEXT("Flare"));
  for(int j=0;j<6;j++){
   V D=A->GetActorRotation().RotateVector(V(.34,FMath::Cos(j*PI/3),FMath::Sin(j*PI/3)));
   auto* A2=Root(Spot+D*21);A2->SetLifeSpan(.22f);
   Part(A2,TEXT("Cube"),V(0),V(.32,.032,.032),Gold,TEXT("Flare"),D.Rotation());
   Sparks.Add({A2,D*(470+j*61)});
  }
  Light(1,Spot,4,13,258);
  UE_LOG(LogTemp,Display,TEXT("Valley shield contact %s"),*Spot.ToString());
 }
 void Knockdown(V Source){
  FinishCast(true);S->Stun=1.95f;Resist=5.5f;
  PC->SetIgnoreMoveInput(true);P->ConsumeMovementInputVector();
  P->SetActorRotation((Source-P->GetActorLocation()).GetSafeNormal2D().Rotation());
  Sound(12);Shake=1.18f;
  if(auto* Ch=::Cast<ACharacter>(P)){
   Ch->GetCharacterMovement()->StopMovementImmediately();
   auto* Anim=Ch->GetMesh()->GetAnimInstance();
   if(Anim&&Fall){
    auto* Clip=Anim->PlaySlotAnimationAsDynamicMontage(Fall,TEXT("DefaultSlot"),.045f,.18f,1.f,1);
    UE_LOG(LogTemp,Display,TEXT("Valley knockdown active %d"),Clip?1:0);
   }
  }
  auto* A=Root(P->GetActorLocation()+Up*66);Stars=A;
  for(int j=0;j<4;j++)Part(A,TEXT("Cube"),V(37*FMath::Cos(j*PI*.5),37*FMath::Sin(j*PI*.5),j%2*9),V(.115,.11,.115),Gold,TEXT("Flare"),FRotator(45,j*90,45));
 }
 void Recover(float Dt){
  Resist=FMath::Max(0.f,Resist-Dt);
  if(S->Stun<=0)return;
  float Old=S->Stun;S->Stun-=Dt;
  if(Old>1.35f&&S->Stun<=1.35f)Sound(13,.54f);
  if(Stars.IsValid()){
   auto* Ch=::Cast<ACharacter>(P);
   V At=Ch?Ch->GetMesh()->GetSocketLocation(TEXT("head")):P->GetActorLocation()+Up*60;
   Stars->SetActorLocationAndRotation(At+Up*37,FRotator(0,S->Time*310,0));
  }
  if(S->Stun<=0||Dead>0){
   S->Stun=0;Destroy(Stars);PC->SetIgnoreMoveInput(false);
   UE_LOG(LogTemp,Display,TEXT("Valley recovered"));
  }
 }
 void Hurt(float Hit,V Source,bool Impact=false){
  if(Dead>0)return;
  float Take=FMath::Min(Hit,S->Armor);
  int Severity=Hit>=20?2:1;
  bool Down=Impact&&Take<=0&&Resist<=0&&S->HP>Hit;
  if(Take>0){
   Block(Source);
   if(Impact)UE_LOG(LogTemp,Display,TEXT("Valley charge blocked shield %.0f"),S->Armor);
  }
  else if(Down)Knockdown(Source);
  else if(S->Stun<=0)if(auto* Ch=::Cast<ACharacter>(P)){
   auto* M=Ch->GetMesh();
   auto* Anim=M?M->GetAnimInstance():nullptr;
   if(Anim&&React[Severity]){
    auto* Reaction=Anim->PlaySlotAnimationAsDynamicMontage(React[Severity],TEXT("DefaultSlot"),.032f,.135f,Severity==0?1.6f:1.23f,1);
    UE_LOG(LogTemp,Display,TEXT("Valley recoil %d active %d"),Severity,Reaction?1:0);
   }
  }
  if(!Down){Sound(Take>0?9:8);if(Take<=0)Shake=.63f;}
  if(Take>0)Popup(V(0),FString::Printf(TEXT("BLOCK %d"),int(Take)),C(1,.74,.2),.84,true);
  if(Hit>Take)Popup(V(0),FString::Printf(TEXT("-%d"),int(Hit-Take)),C(1,.22,.15),1,true);
  S->Armor-=Take;S->HP=FMath::Max(0.f,S->HP-Hit+Take);Peace=0;S->Hurt=Take>0?0:.18f;
  UE_LOG(LogTemp,Display,TEXT("Valley hit: HP %.0f shield %.0f"),S->HP,S->Armor);
  if(S->HP<=0){FinishCast(true);Dead=2;P->DisableInput(PC);Ring(FloorAt(P->GetActorLocation()),Fire,3,1.5f);}
 }
 void Damage(FEnemy& E,float Amount,int K){
  if(E.HP<=0)return;
  E.Freeze=K==1?.073f:K==2?.052f:.035f;
  E.Still=E.Body.IsValid()?E.Body->GetActorLocation():E.Pos;
  Shake=FMath::Max(Shake,K==1?.85f:K==2?.60f:.32f);
  C Hue=K==1?C(1,.53,.11):K==2?C(.25,.91,1):C(.88,.53,1);
  Popup(E.Pos+Up*86,FString::FromInt(int(Amount)),Hue,K==1?1.28f:1.f);
  if(S->Time-LastCue>.073f){Sound(5+K,K==0?.72f:1.f);LastCue=S->Time;}
  AActor* H=Root(E.Pos);Part(H,TEXT("Sphere"),V(0),V(E.Type==2?1.98:1.57),Hue*1.5,TEXT("Flare"));H->SetLifeSpan(E.Freeze+.021f);
  for(int j=0;j<7;j++){
   V Ray=V(FMath::Cos(j*.898),FMath::Sin(j*.898),.36+FMath::Sin(j*1.84)).GetSafeNormal();
   AActor* Spark=Root(E.Pos+Ray*35);
   Part(Spark,TEXT("Cube"),V(0),V(.28,.026,.032),Hue*3,TEXT("Flare"),Ray.Rotation());
   Spark->SetLifeSpan(.17f+.018f*j); Sparks.Add({Spark,Ray*(470+j*76)});
  }
  E.HP-=Amount;AlertPack(E);E.Flash=.18f;
  if(K==2&&E.HP>0)FreezeMob(E,2.8f);
  if(K==1&&E.HP>0)Ignite(E);
  UE_LOG(LogTemp,Display,TEXT("Valley monster %d hit %.1f remains %.1f"),E.Type,Amount,E.HP);
  if(E.HP<=0)Defeat(E);
 }
 void Defeat(FEnemy& E){
  Destroy(E.Flame);Destroy(E.Shell);
  UE_LOG(LogTemp,Display,TEXT("Valley defeated %d time %.3f"),int(&E-Enemies.GetData()),W->GetTimeSeconds());
  {Drop(E);Sound(10);S->Kills++;E.Respawn=W->GetTimeSeconds()+RespawnDelay;E.Alert=false;E.Windup=0;Destroy(E.Body);Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;Ring(FloorAt(E.Pos),Gold,2,1.1f);}
 }
 struct FSpike {TWeakObjectPtr<AActor> IcePart;float Delay;};
 TArray<FSpike> Spikes;
 TWeakObjectPtr<AActor> Wave;
 float WaveAge=0;
 UMaterialParameterCollection* SnowMap=nullptr;
 V FieldOrigin;
 float Winter=0;
 TWeakObjectPtr<AActor> ColdMist;
 void SnowSurface(float t){
  float Strength=FMath::Clamp(FMath::Min(t*6.f,(3.05f-t)*1.6f),0.f,1.f);
  if(SnowMap)if(auto* Params=W->GetParameterCollectionInstance(SnowMap)){
   Params->SetVectorParameterValue(TEXT("SnowField"),C(FieldOrigin.X,FieldOrigin.Y,Strength,FMath::Min(1.f,t*2.38f)));
  }
  if(ColdMist.IsValid()){
   if(t>=3.05f)Destroy(ColdMist);
   else ColdMist->SetActorScale3D(V(1,1,.015+Strength*.985));
  }
 }
 void WinterWind(V Ground){
  FieldOrigin=Ground;Winter=3.05f;Destroy(ColdMist);
  auto* A=Root(Ground);ColdMist=A;
  for(int j=0;j<13;j++){
   float angle=j*2.4f,r=130+82*j;
   V Q=FloorAt(Ground+V(FMath::Cos(angle)*r,FMath::Sin(angle)*r,130));
   Part(A,TEXT("Plane"),Q-Ground+Up*(44+9*(j%3)),V(1.71+j%3*.27,6.4+j%4*.71,1),C(.76,.92,1.18),TEXT("ColdMist"),FRotator(90,j*63,0));
  }
  SnowSurface(0);
 }
 void Halo(V At,V Direction,C Hue,float Size){
  auto* A=Root(At);A->SetActorRotation(Direction.Rotation());
  Part(A,TEXT("Plane"),V(0),V(Size,Size,1),Hue,TEXT("Corona"),FRotator(90,0,0));
  Part(A,TEXT("Plane"),V(0),V(Size*.78,Size*.78,1),Hue*.6f,TEXT("Corona"),FRotator(0,0,0));
  A->SetLifeSpan(.32f);
 }
 void FireTrail(FShot& B,V At,V Delta){
  if(!B.Mesh.IsValid()){
   auto* A=Root(At);B.Mesh=A;
   Part(A,TEXT("Sphere"),V(0),V(.56,.46,.46),Gold,TEXT("Flare"));
   for(int j=0;j<2;j++)Part(A,TEXT("Plane"),V(-84,0,0),V(2.27,1.12,1),C(1.2,.95,.88),TEXT("Burning_Embers"),FRotator(0,180,90*j));
  }
  FRotator Angle=Delta.Rotation();Angle.Roll=B.Age*382;
  B.Mesh->SetActorLocationAndRotation(At,Angle);
 }
 void Nova(V Ground,float Bonus){
  WinterWind(Ground);Destroy(Wave);Wave=Ring(Ground,Ice*.57f,1,0);WaveAge=0;
  Fx(2,0,Ground,Up);Burst(Ground,2);
  auto Shard=[&](V Q,float Height,float Delay){
   V Floor=FloorAt(Q);
   auto* A=Root(Floor);A->SetActorScale3D(V(.003));
   Part(A,TEXT("Cone"),V(0,0,Height*38),V(.48,.43,Height),C(.13,.58,1.13),TEXT("Beast"),FRotator(17,FMath::FRandRange(-180.f,180.f),0));
   Part(A,TEXT("Cone"),V(0,0,Height*39),V(.33,.29,Height*1.12),Ice*.48f,TEXT("Flare"),FRotator(-10,0,0));
   Spikes.Add({A,Delay});
  };
  for(int j=0;j<20;j++){
   float a=j*2.4f,r=205+j*58;
   Shard(Ground+V(FMath::Cos(a)*r,FMath::Sin(a)*r,120),.78f+(j%3)*.25f,r*.00032f);
  }
  int Hits=0;
  for(auto& E:Enemies)if(E.HP>0&&E.Body.IsValid()&&V::Dist2D(E.Pos,Ground)<=1400&&FMath::Abs(E.Pos.Z-Ground.Z)<520){
   Shard(E.Pos,1.94f,0);Damage(E,46*Bonus,2);++Hits;
  }
  UE_LOG(LogTemp,Display,TEXT("Valley nova enemies %d"),Hits);
 }
 void IceTick(float Dt){
  if(Winter>0){Winter=FMath::Max(0.f,Winter-Dt);SnowSurface(3.05f-Winter);}
  if(Wave.IsValid()){
   WaveAge+=Dt;
   if(WaveAge>.52f)Destroy(Wave);
   else Wave->SetActorScale3D(V(1.1+WaveAge*59));
  }
  for(int j=Spikes.Num()-1;j>=0;j--){
   auto& I=Spikes[j];I.Delay-=Dt;
   float t=-I.Delay;
   if(t>1.28f||!I.IcePart.IsValid()){Destroy(I.IcePart);Spikes.RemoveAtSwap(j);continue;}
   if(t<0)continue;
   float Z=FMath::Clamp(FMath::Min(t*7,(1.28f-t)*3),.004f,1.f);
   I.IcePart->SetActorScale3D(V(FMath::Sqrt(Z),FMath::Sqrt(Z),Z));
  }
 }
 void Cast(int K){
  if(!IsValid(P)||Dead>0||S->CD[K]>0)return;
  S->CD[K]=Reload[K];Sound(K,K<3?.58f:.83f);
  V Loc=P->GetActorLocation(),Ground=FloorAt(Loc);
  UE_LOG(LogTemp,Display,TEXT("Valley cast %d HP %.1f"),K,S->HP);
  if(K==3){
   Burst(Loc,3);if(S->HP<100)Popup(Loc,FString::Printf(TEXT("+%d"),FMath::RoundToInt(FMath::Min(32.f,100-S->HP))),C(.17,1,.49),1.12,true);
   S->HP=FMath::Min(100.f,S->HP+32);HealTime=3;
   Destroy(Heal);AActor* A=Ring(Ground,Jade,3.8f,0);Heal=A;
   Part(A,TEXT("Sphere"),V(0,0,124),V(1.43,1.43,3.53),Jade*.68f,TEXT("Bloom"));
   Part(A,TEXT("Sphere"),V(0,0,95),V(2.3,2.3,2.8),Jade,TEXT("Bloom"));
   Part(A,TEXT("Plane"),V(0,0,23),V(2.4,2.4,1),Jade*.6f,TEXT("Rune"));return;
  }
  if(K==4){
   Burst(Loc,4);S->Armor=ShieldCapacity;Protect=6;Destroy(Shield);auto* A=Root(Loc);Shield=A;
   Part(A,TEXT("Sphere"),V(0),V(2.62,2.62,2.78),Gold,TEXT("Aegis"));
   Part(A,TEXT("Plane"),V(0,0,-73),V(2.35,2.35,1),Gold,TEXT("Rune"));return;
  }
  if(K==2){Nova(Ground,Empower>0?1.5f:1.f);if(Empower>0)--Empower;return;}
  SelectTarget();
  int Goal=Locked;
  V LocDir=PC->GetControlRotation().Vector().GetSafeNormal2D();
  V To=Goal>=0?Enemies[Goal].Pos:FloorAt(Loc+LocDir*1450)+Up*35;
  V Dir=(To-Loc).GetSafeNormal2D();
  V From=Palm();
  Halo(From,Dir,K?Fire:Violet,2.15f);Burst(From,K);
  if(Goal>=0){P->SetActorRotation(Dir.Rotation());AlertPack(Enemies[Goal]);}
  int FirstShot=Shots.Num();
  if(K==0){
   ArcTarget=Goal;ArcAim=To;ArcBonus=Empower>0?1.5f:1.f;
   if(Empower>0)--Empower;
   if(ArcPose.IsValid())if(auto* Ch=::Cast<ACharacter>(P))if(auto* Anim=Ch->GetMesh()->GetAnimInstance())
    Anim->Montage_SetPlayRate(ArcPose.Get(),.052f);
   ArcFx=Fx(0,0,From,To-From);LaunchBolt();return;
  }else{
   Fx(1,0,From,To-From);
   Shots.Add(FShot{K,Goal,From,To,0.f,FMath::Clamp(float((To-From).Size()/1580),.27f,1.4f),nullptr,nullptr});
  }
  if(Empower>0){--Empower;for(int n=FirstShot;n<Shots.Num();n++)Shots[n].Bonus=1.5f;}
 }
 struct FSpark {TWeakObjectPtr<AActor> Body;V Velocity;};
 TArray<FSpark> Sparks;
 void EnemyBolt(FEnemy& E){
  const int K=E.Type;
  auto& T=Skill(K);
  V Dir=(E.Aim-E.Pos).GetSafeNormal();
  V From=E.Pos+Dir*(K>=6?99:42)+Up*(K==8?69:K==6?31:28);
  auto* A=Root(From);
  A->SetActorRotation((E.Aim-From).Rotation());
  if(K==2){
   Part(A,TEXT("Cube"),V(0),V(.59,.47,.55),C(.34,.13,.067),TEXT("Beast"),FRotator(34,20,33));
   Part(A,TEXT("Sphere"),V(0),V(.63),Fire*.8f,TEXT("Flare"));
  }else if(K==6){
   for(int j=0;j<3;j++)Part(A,TEXT("Plane"),V(-31*j,0,0),V(.77+j*.32,.77+j*.32,1),T.Hue*(1-.29f*j),TEXT("Rune"),FRotator(90,0,0));
  }else if(K==5){
   for(int j=-1;j<=1;j++)Part(A,TEXT("Cone"),V(-32*FMath::Abs(j),j*18,0),V(.18,.21,.97),Ice,TEXT("Flare"),FRotator(90-j*9,0,0));
  }else{
   Part(A,TEXT("Sphere"),V(0),V(.32),T.Hue,TEXT("Flare"));
   for(int j=0;j<4;j++){
    V D(-15,23*FMath::Cos(j*PI*.5),23*FMath::Sin(j*PI*.5));
    Part(A,K==0?TEXT("Cube"):TEXT("Sphere"),D,K==3?V(.17):V(.48,.091,.115),T.Hue*.68f,TEXT("Flare"),FRotator(18,0,45+j*90));
   }
  }
  Part(A,TEXT("Sphere"),V(-48,0,0),V(1.12,.145,.145),T.Hue*.39f,TEXT("Bloom"));
  float Time=FMath::Clamp(float((E.Aim-From).Size()/T.Speed),.38f,1.33f);
  Shots.Add(FShot{3+K,-1,From,E.Aim,0,Time,nullptr,A});
  if(E.Warn.IsValid()){E.Warn->SetLifeSpan(Time);E.Warn.Reset();}
  Sound(14,.45f);
  UE_LOG(LogTemp,Display,TEXT("Valley enemy bolt %s pack %d"),T.Name,E.Pack);
 }
 void EnemyImpact(V At,const FSkill& T){
  Ring(FloorAt(At),T.Hue,T.Radius*.02f,.29f);
  auto* Flash=Root(At-Up*31);
  Part(Flash,TEXT("Sphere"),V(0),V(1.38),T.Hue,TEXT("Bloom"));Flash->SetLifeSpan(.17f);
  for(int j=0;j<5;j++){
   V D=V(FMath::Cos(j*1.257),FMath::Sin(j*1.257),.55+.32*(j%2)).GetSafeNormal();
   auto* A=Root(At-Up*53+D*32);
   Part(A,TEXT("Cube"),V(0),V(.44,.044,.044),T.Hue,TEXT("Flare"),D.Rotation());
   A->SetLifeSpan(.23f);Sparks.Add({A,D*(635+j*56)});
  }
 }
 void Projectiles(float Dt){
  for(int i=Sparks.Num()-1;i>=0;--i){
   auto& D=Sparks[i];
   if(!D.Body.IsValid()){Sparks.RemoveAtSwap(i);continue;}
   D.Velocity.Z-=1120*Dt; D.Body->AddActorWorldOffset(D.Velocity*Dt);
   D.Body->SetActorScale3D(V(FMath::Min(1.f,D.Body->GetLifeSpan()*7)));
  }
  for(int i=Shots.Num()-1;i>=0;i--){
   auto& B=Shots[i];B.Age+=Dt;if(B.Age<0)continue;
   if(B.Target>=0&&Enemies[B.Target].HP>0)B.To=Enemies[B.Target].Pos;
   V Delta=B.To-B.From,Point=B.From+Delta*FMath::Min(1.f,B.Age/B.Time);
   if(B.Type<3&&(S->Casting<0||B.Type==0))Light(0,Point+Up*7,B.Type,B.Type==1?6.f:4.f,198);
   if(B.Type==1){
    FireTrail(B,Point,Delta);
    if(!B.Trail.IsValid()&&B.Age<=Dt)B.Trail=Fx(B.Type,1,B.From,Delta);
    if(B.Trail.IsValid())B.Trail->SetWorldLocationAndRotation(Point,Delta.Rotation());
   }
   if(B.Type>=3&&B.Mesh.IsValid()){
    float t=FMath::Min(1.f,B.Age/B.Time);
    float H=Skill(B.Type-3).Arc;
    Point.Z+=4*t*(1-t)*H;
    FRotator Rot=(Delta+Up*(4*H*(1-2*t))).Rotation();Rot.Roll=t*315;
    B.Mesh->SetActorLocationAndRotation(Point,Rot);
   }
   if(B.Age<B.Time)continue;
   if(B.Trail.IsValid()){B.Trail->Deactivate();B.Trail->SetAutoDestroy(true);}
   Destroy(B.Mesh);
   if(B.Type>=3){
    const auto& T=Skill(B.Type-3);
    EnemyImpact(B.To,T);
    if(V::Dist2D(P->GetActorLocation(),B.To)<T.Radius)Hurt(T.Hit,B.From);
   }else{
    Halo(B.To,Delta,B.Type?Fire:Violet,B.Type?3.83f:1.73f);Burst(B.To,B.Type);
    if(B.Type)Fx(B.Type,2,B.To,-Delta);
    if(B.Type==1){
     bool Hit=false;
     for(auto& E:Enemies)if(E.HP>0&&E.Body.IsValid()&&V::Dist(E.Pos,B.To)<355){
      Damage(E,58*B.Bonus,1);Hit=true;
     }
     if(Hit&&S->HP>0){
      S->AddTide(FireHitGain);
      UE_LOG(LogTemp,Display,TEXT("Valley confirmed fire tide %d"),S->Tide);
     }
    }else if(B.Target>=0&&Enemies[B.Target].HP>0&&Enemies[B.Target].Body.IsValid())Damage(Enemies[B.Target],17*B.Bonus,B.Type);
   }
   Shots.RemoveAtSwap(i);
  }
 }
 bool Rush(FEnemy& E,V Loc,float Dt,float Height,float Dist){
  int K=E.Type;
  if(K!=6&&K!=7&&K!=9)return false;
  E.RamCD-=Dt;
  if(!E.Alert||E.Chill>0){
   if(E.Ram>0){Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;}
   return false;
  }
  if(E.Ram<=0&&E.Windup<=0&&Dist>=355&&Dist<1540&&E.RamCD<=0&&NextRam<=S->Time&&S->Stun<=0){
   E.Ram=1.01f;E.RamCD=8;NextRam=S->Time+4.8f;
   E.Ray=(Loc-E.Pos).GetSafeNormal2D();E.Remain=Dist+237;
   auto* A=Root(FloorAt(Loc)+Up*7);E.Warn=A;
   Part(A,TEXT("Plane"),V(0),V(3.2,3.2,1),Fire,TEXT("Rune"));
   for(int j=1;j<=4;j++){
    V X=FloorAt(E.Pos+E.Ray*(Dist*j*.2))+Up*11-A->GetActorLocation();
    for(int k:{-1,1})Part(A,TEXT("Cube"),X+V::CrossProduct(Up,E.Ray)*(k*20),V(.62,.051,.034),Fire,TEXT("Flare"),FRotator(0,E.Ray.Rotation().Yaw-k*41,0));
   }
   Sound(11,.82f);
   UE_LOG(LogTemp,Display,TEXT("Valley charge %d"),K);
  }
  if(E.Ram<=0)return false;
  E.Ram-=Dt;
  if(E.Ram<=0){
   float Step=FMath::Min(E.Remain,Dt*(K==9?1470.f:1830.f));
   V Prev=E.Pos;E.Pos+=E.Ray*Step;E.Remain-=Step;
   E.Pos.Z=FloorAt(E.Pos).Z+Height;
   double Along=FMath::Clamp(V::DotProduct(Loc-Prev,E.Ray),0.,double(Step));
   bool Hit=V::Dist2D(Prev+E.Ray*Along,Loc)<(K==9?155:128)&&FMath::Abs(Loc.Z-E.Pos.Z)<180;
   if(Hit||E.Remain<=1){
    if(Hit)Hurt(K==9?23:K==7?18:14,E.Pos,true);
    E.Attack=2.1f;Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;
   }else E.Ram=UE_SMALL_NUMBER; // Keep the dash active until contact or the end of the marked lane.
  }
  return true;
 }
 void Think(FEnemy& E,V Loc,float Dt,FVector2D View){
  if(E.HP<=0){
   if(W->GetTimeSeconds()<E.Respawn)return;
   UE_LOG(LogTemp,Display,TEXT("Valley respawn %d time %.3f"),int(&E-Enemies.GetData()),W->GetTimeSeconds());
   E.HP=E.Max;E.Pos=E.Home;E.Chill=0;E.Attack=2;
   E.Respawn=0;E.RamCD=2;E.Flash=0;E.Freeze=0;E.Returning=E.Chasing=E.Alert=false;E.Burn=0;E.FireTick=0;
  }
  // Keep pursuing and returning animals alive when their home leaves the streaming radius.
  const double FromHome=V::DistSquared2D(E.Home,Loc);
  if(FromHome>FMath::Square(4300.)&&!E.Alert&&(!E.Returning||V::DistSquared2D(Loc,E.Pos)>FMath::Square(4300.))){
   if(E.Body.IsValid()){Destroy(E.Body);Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;Destroy(E.Flame);Destroy(E.Shell);E.Pos=E.Home;E.Returning=E.Chasing=E.Alert=false;E.Windup=0;}
   return;
  }
  const int K=E.Type;const auto& T=Skill(K);bool Ranged=T.Speed>0;
  const auto& Kind=Wildlife[K];
  const float Height=Kind.PivotZ;
  if(!E.Body.IsValid()){
   if(!E.Grounded){
    FHitResult H;FCollisionQueryParams Q;Q.AddIgnoredActor(P);
    if(!W->LineTraceSingleByChannel(H,E.Home+Up*60000,E.Home-Up*60000,ECC_Visibility,Q))return;
    E.Home=H.ImpactPoint+Up*Height;E.Pos=E.Home;E.Grounded=true;
   }
   Model(E);
  }
  V Delta=Loc-E.Pos;double Dist=Delta.Size2D();
  bool Safe=V::Dist2D(Loc,Spawn)<245;
  if(!Safe&&Dist<(Ranged?1850:1740)&&Dead<=0)AlertPack(E);
  if(E.Alert&&(Dist>3500||FromHome>FMath::Square(5600.)||Dead>0)){
   E.Alert=E.Chasing=false;E.Returning=true;E.Windup=0;Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;
   UE_LOG(LogTemp,Display,TEXT("Valley return %d range %.0f"),K,Dist);
  }
  if(E.Freeze>0){E.Freeze-=Dt;E.Body->SetActorLocation(E.Still);return;}
  E.Chill-=Dt;E.Flash-=Dt;Status(E,Dt);if(E.HP<=0)return;
  static constexpr float ChaseSpeed[]={498,460,390,355,578,552,568,524,497,465};
  const float Speed=ChaseSpeed[K];
  const float AttackRange=T.Range+12.f;
  // Leave room for melee separation without creating a gap between hit and chase.
  const float StopRange=Ranged?T.Range*.58f:T.Range*.98f;
  const float ResumeRange=Ranged?StopRange+55.f:AttackRange;
  if(E.Alert&&!E.Chasing&&Dist>ResumeRange){
   E.Chasing=true;
   UE_LOG(LogTemp,Display,TEXT("Valley chase %d from %.0f stop %.0f"),K,Dist,StopRange);
  }
  if(E.Chasing&&Dist<=StopRange+2){
   E.Chasing=false;
   UE_LOG(LogTemp,Display,TEXT("Valley in range %d at %.0f"),K,Dist);
  }
  const V Before=E.Pos;
  bool Charging=Rush(E,Loc,Dt,Height,Dist);
  // Give the player space after a charge. Move around the camera side
  // of the character instead of stacking large bodies over the caster.
  if(!Charging&&E.Chill<=0&&E.Alert&&E.Windup<=0&&Dist<425){
   V Away=Delta.IsNearlyZero()?P->GetActorForwardVector():-Delta.GetSafeNormal2D();
   V Forward=PC->GetControlRotation().Vector().GetSafeNormal2D();
   V Side=V::CrossProduct(Up,Forward);
   float Gap=K==9?216.f:K>=6?188.f:K==2?201.f:150.f;
   if(Dist<Gap||V::DotProduct(Away,Forward)<-.34){
    if(V::DotProduct(Away,Forward)<-.34){
     double Sign=V::DotProduct(Away,Side)>=0?1.:-1.;
     Away=(Side*Sign+Forward*.08).GetSafeNormal();
    }
    V Offset=Loc+Away*Gap-E.Pos;
    E.Pos+=Offset.GetSafeNormal2D()*FMath::Min(double(470.f*Dt),Offset.Size2D());
    E.Pos.Z=FloorAt(E.Pos).Z+Height;
    Delta=Loc-E.Pos;Dist=Delta.Size2D();
   }
  }
  if(!Charging&&E.Chill<=0){
   V Move=E.Alert?Delta:E.Home-E.Pos;
   if(!E.Alert&&Move.Size2D()<4){E.Returning=false;E.HP=FMath::Min(E.Max,E.HP+12*Dt);}
   else if(E.Windup<=0&&(!E.Alert||E.Chasing)){
    const float Remaining=FMath::Max(0.f,float(Move.Size2D())-(E.Alert?StopRange:0.f));
    E.Pos+=Move.GetSafeNormal2D()*FMath::Min(Remaining,Speed*Dt);
    E.Pos.Z=FloorAt(E.Pos).Z+Height;
    Delta=Loc-E.Pos;Dist=Delta.Size2D();
   }
   if(E.Alert){
    E.Attack-=Dt;
    if(E.Windup>0){
     E.Windup-=Dt;
     if(E.Windup<=0){
      Destroy(E.Focus);
      E.Recovery=.28f;
      if(Ranged)EnemyBolt(E);
      else{
       Destroy(E.Warn);Destroy(E.Focus);E.Ram=0;
       if(V::Dist2D(E.Aim,Loc)<T.Radius)Hurt(T.Hit,E.Pos);
      }
      E.Attack=T.Cooldown+FMath::FRandRange(-.24f,.41f);
     }
    }else if(Dist<=AttackRange&&E.Attack<=0&&(!Ranged||NextVolley<=S->Time)){
     E.Windup=T.CastTime;E.Aim=Loc;E.Warn=Ring(FloorAt(Loc),Fire,T.Radius*.02f,0);
     if(Ranged){
      NextVolley=S->Time+.56f;
      auto* A=Root(E.Pos);E.Focus=A;
      Part(A,TEXT("Sphere"),V(0),V(.36),T.Hue,TEXT("Flare"));
      Part(A,TEXT("Plane"),V(0),V(1.24,1.24,1),T.Hue,TEXT("Rune"),FRotator(90,0,0));
      A->SetActorScale3D(V(.12));
     }
    }
   }
  }
  if(E.Focus.IsValid()){
   float p=1-E.Windup/T.CastTime;
   E.Focus->SetActorLocationAndRotation(E.Pos+Delta.GetSafeNormal2D()*(K>=6?112:55)+Up*(K==8?72:36),FRotator(0,Delta.Rotation().Yaw,280*p));
   E.Focus->SetActorScale3D(V(.19+.85*p));
  }
  const bool Moving=V::DistSquared2D(Before,E.Pos)>.001;
  Animate(E,Dt,Moving,Charging,T.CastTime);
  const V Pivot=E.Pos+Up*(Kind.Flying?9.f*FMath::Sin(2.f*PI*E.Phase):0.f);
  const V Facing=Charging?E.Ray:Moving?E.Pos-Before:Delta;
  E.Body->SetActorLocationAndRotation(Pivot,FRotator(0,Facing.Rotation().Yaw,0));
  FVector2D XY;
  if(Dist<2500&&PC->ProjectWorldLocationToScreen(Pivot+Up*Kind.LabelZ,XY))
   S->Marks.Add({XY/View,E.HP/E.Max,E.Chill>0,Locked>=0 && &Enemies[Locked]==&E,FMath::CeilToInt(E.HP),int(E.Max),K});
 }
 void Init(UGameViewportClient* Client,FVector2D View){
  auto Setting=[](const TCHAR* Key,float Default,float Low,float High){
   float Value=Default;
   if(GConfig)GConfig->GetFloat(TEXT("BambooValley.Combat"),Key,Value,GGameIni);
   return FMath::Clamp(Value,Low,High);
  };
  Reload[3]=Setting(TEXT("HealCooldown"),DefaultHealCooldown,1,600);
  Reload[4]=Setting(TEXT("ShieldCooldown"),DefaultShieldCooldown,1,600);
  RespawnDelay=Setting(TEXT("MonsterRespawn"),300,1,3600);
  ShieldCapacity=Setting(TEXT("ShieldCapacity"),240,1,99999);
  UE_LOG(LogTemp,Display,TEXT("Valley settings shield %.0f cooldown %.1f heal cooldown %.1f respawn %.1f"),ShieldCapacity,Reload[4],Reload[3],RespawnDelay);
  if(FAndroidPlatformRHIFramePacer::IsEnabled()){
   int Hz=FAndroidPlatformRHIFramePacer::SupportsFramePace(120)?120:FAndroidPlatformRHIFramePacer::SupportsFramePace(90)?90:60;
   int Actual=FAndroidPlatformRHIFramePacer::SetFramePace(Hz);
   if(Actual>60)FAndroidMisc::SetNativeDisplayRefreshRate(Actual);
   UE_LOG(LogTemp,Display,TEXT("Valley pace %d"),Actual);
  }
  Camera=P->FindComponentByClass<UCameraComponent>();
  Enemies.Reset();Shots.Reset();Assets.Reset();
  S=MakeShared<FState>();LoadWildlife();Spawn=P->GetActorLocation();Seed();
  for(int i=0;i<3;i++){
   FString Stem=TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/MM_HitReact_Front_");
   React[i]=Load<UAnimSequence>(Stem+(i==0?TEXT("Lgt_01"):i==1?TEXT("Med_01"):TEXT("Hvy_01")));
  }
  for(int i=0;i<5;i++)Gestures[i]=Load<UAnimSequence>(FString::Printf(TEXT("/Game/SpellArt/A_Cast%d"),i));
  SnowMap=Load<UMaterialParameterCollection>(TEXT("/Game/SpellArt/MPC_IceNova"));
  Fall=Load<UAnimSequence>(TEXT("/Game/SpellArt/A_RamRecovery"));
  for(int i=0;i<17;i++)Cues[i]=Load<USoundWave>(FString::Printf(TEXT("/Game/SpellArt/Cue%d"),i));
  S->Trigger=[this](int K){BeginCast(K);};
  S->Menu=[this](int K){Menu(K);}; Restore();
  for(int i=0;i<12;i++)S->Bag[i].SetResourceObject(Load<UTexture2D>(FString::Printf(TEXT("/Game/SpellArt/Bag%d"),i)));
  for(int i=0;i<5;i++)S->Icons[i].SetResourceObject(Load<UTexture2D>(FString::Printf(TEXT("/Game/SpellArt/Spell%d"),i)));
  for(int i=0;i<3;i++)for(int j=0;j<(i==0?1:3);j++)if(i!=2||j!=1)Load<UNiagaraSystem>(FxName(i,j));
  for(auto N:{TEXT("Beast"),TEXT("Aegis"),TEXT("Flare"),TEXT("Bloom"),TEXT("Rune"),TEXT("Burning_Embers"),TEXT("Frost_Shell"),TEXT("ColdMist"),TEXT("Corona")})Load<UMaterialInterface>(FString(TEXT("/Game/SpellArt/M_"))+N);
  float U=FMath::Min(float(View.Y*.144),float(View.X*.107));
  // This level adds UI_TouchSimple from its player controller even when
  // DefaultTouchInterface=None. Remove just that overlay, preserving other UI.
  TArray<UUserWidget*> Existing;
  UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W,Existing,UUserWidget::StaticClass(),true);
  for(auto* Widget:Existing)if(Widget->GetClass()->GetName()==TEXT("UI_TouchSimple_C"))Widget->RemoveFromParent();
  SAssignNew(Panel,SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
   +SOverlay::Slot()[SNew(SHud,S)]
   +SOverlay::Slot()[SAssignNew(Controls,SThumbControls,S)];
  Panel->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,U*.34f,U*.78f,0)[SNew(SInventory,S,0,U*1.32f)];
  Panel->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0,U*2.39f,U*3.30f,0)[SAssignNew(Pickup,SInventory,S,1,U*1.35f)];
  Panel->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SAssignNew(Window,SInventory,S,2,U*1.49f)];
  Window->SetVisibility(EVisibility::Collapsed);Pickup->SetVisibility(EVisibility::Collapsed);
  Client->AddViewportWidgetContent(Panel.ToSharedRef(),70);
  UE_LOG(LogTemp,Display,TEXT("Valley ready %d enemies %d assets %.1f px"),Enemies.Num(),Assets.Num(),U);
 }
 void Tick(UWorld* World,ELevelTick TickType,float Delta){
  if(!World||!World->IsGameWorld()||!World->HasBegunPlay()||!World->GetGameViewport())return;
  PC=World->GetFirstPlayerController();if(!PC)return;
  P=PC->GetPawn();if(!P)return;
  FVector2D View;auto* Client=World->GetGameViewport();Client->GetViewportSize(View);
  if(View.X<100||View.Y<100)return;
  if(World!=W){ReleaseChannel();JumpCharacter.Reset();W=World;Init(Client,View);}
  float Dt=FMath::Min(Delta,.125f);
  for(float& Press:S->Pulse)Press=FMath::Max(0.f,Press-Dt);
  UpdateJump();Feedback(Dt);Illuminate(Dt);if(S->Open)return;S->Time+=Dt;S->Hurt-=Dt;S->Marks.Reset();Peace+=Dt;
  for(float& T:S->CD)T=FMath::Max(0.f,T-Dt);
  S->UpdateVitals(Dt);
  if(Dead>0){
   Dead-=Dt;
   if(Dead<=0){
    P->SetActorLocation(Spawn,false,nullptr,ETeleportType::TeleportPhysics);P->EnableInput(PC);
    S->HP=S->HealthTrail=100;S->Mana=MaxMana;S->RegenWait=S->NeedMana=0;
    S->Tide=InitialTide;S->NeedTide=S->TideFlash=0;
    for(auto& E:Enemies){E.Attack=4;E.Returning=E.Chasing=E.Alert=false;E.Pos=E.Home;E.Ram=0;E.Windup=0;Destroy(E.Warn);Destroy(E.Focus);}
   }
  }else if(Peace>9)S->HP=FMath::Min(100.f,S->HP+Dt*3);
  V Loc=P->GetActorLocation();
  if(Heal.IsValid()){
   HealTime-=Dt;
   if(HealTime<=0||Dead>0)Destroy(Heal);
   else{Heal->SetActorLocation(Loc-Up*83);S->HP=FMath::Min(100.f,S->HP+Dt*8);}
  }
  if(Shield.IsValid()){
   Protect-=Dt;
   if(Protect<=0||S->Armor<=0||Dead>0){Destroy(Shield);S->Armor=0;}
   else Shield->SetActorLocation(Loc);
  }
  for(auto& E:Enemies)Think(E,Loc,Dt,View);
  Recover(Dt);IceTick(Dt);Channel(Loc,Dt);Projectiles(Dt);SelectTarget();LootTick(Loc,Dt);
 }
public:
 virtual void StartupModule()override{
  InputHandle=FWorldDelegates::OnWorldPreActorTick.AddRaw(this,&FValley::InputTick);
  Handle=FWorldDelegates::OnWorldPostActorTick.AddRaw(this,&FValley::Tick);
 }
 virtual void ShutdownModule()override{
  FWorldDelegates::OnWorldPostActorTick.Remove(Handle);
  FWorldDelegates::OnWorldPreActorTick.Remove(InputHandle);
  if(S){S->Trigger=nullptr;S->Menu=nullptr;}
  ReleaseChannel();Controls.Reset();Panel.Reset();S.Reset();Assets.Reset();
 }
};
}
using FValleyGameModule=Valley::FValley;
IMPLEMENT_PRIMARY_GAME_MODULE(FValleyGameModule,BambooValley,"BambooValley");
