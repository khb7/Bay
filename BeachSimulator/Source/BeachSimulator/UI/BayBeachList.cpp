#include "BayBeachList.h"
#include "BayNewBeach.h"
#include "BaySession.h"
#include "BayUISubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"

#define LOCTEXT_NAMESPACE "Bay"

UBayBeachList::UBayBeachList(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;   // Back = 닫기 → 타이틀
}

TOptional<FUIInputConfig> UBayBeachList::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

UWidget* UBayBeachList::NativeGetDesiredFocusTarget() const
{
	for (const FRow& R : Rows) { if (R.Button.IsValid() && R.Button->GetIsEnabled()) { return R.Button.Get(); } }
	return NewBeach;
}

FText UBayBeachList::GetRowStatus(int32 i) const
{
	return Rows.IsValidIndex(i) && Rows[i].Status.IsValid() ? Rows[i].Status->GetText() : FText::GetEmpty();
}

void UBayBeachList::BuildTree()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBoxSlot* TS = V->AddChildToVerticalBox(MakeText(FBayStyle::FontTitle, FBayStyle::Ink, LOCTEXT("ListTitle", "해변 목록")));
	TS->SetHorizontalAlignment(HAlign_Center);
	TS->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>();
	RowsBox = WidgetTree->ConstructWidget<UVerticalBox>();
	Scroll->AddChild(RowsBox);
	USizeBox* ScrollSize = WidgetTree->ConstructWidget<USizeBox>();
	ScrollSize->SetMaxDesiredHeight(430.f);
	ScrollSize->SetContent(Scroll);
	UVerticalBoxSlot* SS = V->AddChildToVerticalBox(ScrollSize);
	SS->SetHorizontalAlignment(HAlign_Fill);
	NewBeach = MakeButton(LOCTEXT("ListNewBeach", "새 해변"), FBayStyle::FontBody, [this]()
	{
		if (UBayUISubsystem* Sub = UBayUISubsystem::Get(this)) { Sub->Push(EBayUILayer::Menu, UBayNewBeach::StaticClass()); }
	});
	UVerticalBoxSlot* NS = V->AddChildToVerticalBox(NewBeach);
	NS->SetHorizontalAlignment(HAlign_Fill);
	NS->SetPadding(FMargin(0.f, 14.f, 0.f, 0.f));
	UBayText* Hint = MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted);
	SetCloseHint(Hint, LOCTEXT("ListHint", "{0} 닫기"));
	UVerticalBoxSlot* HS = V->AddChildToVerticalBox(Hint);
	HS->SetHorizontalAlignment(HAlign_Center);
	HS->SetPadding(FMargin(0.f, 12.f, 0.f, 0.f));
	WidgetTree->RootWidget = MakeMenuFrame(V, 640.f);
}

void UBayBeachList::NativeOnActivated()
{
	Refresh();   // 열 때마다 (새 해변 화면 · 확인창에서 돌아올 때도 — 지운 뒤 · 스택이 다시 쓸 때)
	Super::NativeOnActivated();
}

void UBayBeachList::Refresh()
{
	if (!RowsBox) { return; }
	RowsBox->ClearChildren();
	for (UBayButton* B : RowButtons) { Buttons.Remove(B); }
	RowButtons.Reset();
	Thumbs.Reset();
	Rows.Reset();
	const FTimespan ToLocal = FDateTime::Now() - FDateTime::UtcNow();
	for (FBaySaveHeader& H : BaySaveFiles::List())
	{
		FRow R;
		R.H = MoveTemp(H);
		const FString Id = R.H.Id;
		// 줄 단추: 썸네일 · 이름 · 정보 · 상태
		UBayButton* B = MakeButton(FText::FromString(R.H.Name), FBayStyle::FontBody, [this, Id]()
		{
			UBaySession* Ses = UBaySession::Get(this);
			FText Err;
			if (Ses && !Ses->LoadBeach(Id, Err))
			{
				for (FRow& X : Rows) { if (X.H.Id == Id && X.Status.IsValid()) { X.Status->SetText(Err); } }
			}
		}, R.H.bLoadable);
		B->Label->SetJustification(ETextJustify::Left);
		UHorizontalBox* Content = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* ThumbBox = WidgetTree->ConstructWidget<USizeBox>();
		ThumbBox->SetWidthOverride(128.f);
		ThumbBox->SetHeightOverride(80.f);
		UImage* Img = WidgetTree->ConstructWidget<UImage>();
		UTexture2D* Tex = R.H.ThumbPng.Num() > 0 ? FImageUtils::ImportBufferAsTexture2D(R.H.ThumbPng) : nullptr;
		if (Tex) { Img->SetBrushFromTexture(Tex, false); Thumbs.Add(Tex); R.Thumb = Tex; }
		else { Img->SetColorAndOpacity(FLinearColor(0.1f, 0.1f, 0.1f, 1.f)); }
		ThumbBox->SetContent(Img);
		UHorizontalBoxSlot* IS = Content->AddChildToHorizontalBox(ThumbBox);
		IS->SetVerticalAlignment(VAlign_Center);
		IS->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
		UVerticalBox* Text = WidgetTree->ConstructWidget<UVerticalBox>();
		Text->AddChildToVerticalBox(B->Label);
		if (!R.H.bBroken)
		{
			const int32 Sec = FMath::Max(0, FMath::FloorToInt(R.H.SimTime));
			const FText Info = FText::Format(LOCTEXT("ListInfo", "마지막 플레이 {0} · 시뮬 {1}:{2}"), FText::FromString((R.H.LastPlayedUtc + ToLocal).ToString(TEXT("%Y-%m-%d %H:%M"))),
				FText::AsNumber(Sec / 60), FText::FromString(FString::Printf(TEXT("%02d"), Sec % 60)));
			Text->AddChildToVerticalBox(MakeText(FBayStyle::FontSmall, FBayStyle::InkMuted, Info));
		}
		const FText Status = !R.H.bLoadable ? R.H.WhyNot : R.H.bFromBak ? LOCTEXT("ListFromBak", "마지막 저장이 깨져 직전 저장을 엶") : FText::GetEmpty();
		UBayText* St = MakeText(FBayStyle::FontSmall, R.H.bLoadable ? FBayStyle::Accent : FBayStyle::InkMuted, Status);
		Text->AddChildToVerticalBox(St);
		R.Status = St;
		UHorizontalBoxSlot* TxS = Content->AddChildToHorizontalBox(Text);
		TxS->SetVerticalAlignment(VAlign_Center);
		TxS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		B->SetContent(Content);
		R.Button = B;
		RowButtons.Add(B);
		// 삭제 → 확인창 (되돌릴 수 없음)
		const FString Name = R.H.Name;
		UBayButton* D = MakeButton(LOCTEXT("ListDelete", "삭제"), FBayStyle::FontSmall, [this, Id, Name]()
		{
			UBayUISubsystem* Sub = UBayUISubsystem::Get(this);
			if (!Sub) { return; }
			TWeakObjectPtr<UBayBeachList> Self(this);
			Sub->Confirm(FText::Format(LOCTEXT("ListDeleteConfirm", "'{0}' 을(를) 지웁니다. 되돌릴 수 없습니다"), FText::FromString(Name)), [Self, Id](bool bYes)
			{
				if (!bYes) { return; }
				BaySaveFiles::Delete(Id);
				if (Self.IsValid()) { Self->Refresh(); }
			});
		});
		R.Delete = D;
		RowButtons.Add(D);
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* BS = Line->AddChildToHorizontalBox(B);
		BS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		UHorizontalBoxSlot* DS = Line->AddChildToHorizontalBox(D);
		DS->SetVerticalAlignment(VAlign_Center);
		DS->SetPadding(FMargin(FBayStyle::Gap, 0.f, 0.f, 0.f));
		UVerticalBoxSlot* LS = RowsBox->AddChildToVerticalBox(Line);
		LS->SetHorizontalAlignment(HAlign_Fill);
		LS->SetPadding(FMargin(0.f, FBayStyle::Gap * 0.5f));
		Rows.Add(MoveTemp(R));
	}
	if (Rows.IsEmpty())
	{
		RowsBox->AddChildToVerticalBox(MakeText(FBayStyle::FontBody, FBayStyle::InkMuted, LOCTEXT("ListEmpty", "저장한 해변이 없습니다")));
	}
}

#undef LOCTEXT_NAMESPACE
