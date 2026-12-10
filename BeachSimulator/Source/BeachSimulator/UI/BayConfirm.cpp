#include "BayConfirm.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputModeTypes.h"
#include "Components/Overlay.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "Bay"

UBayConfirm::UBayConfirm(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	bIsModal = true;
}

TOptional<FUIInputConfig> UBayConfirm::GetDesiredInputConfig() const
{
	return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture, EMouseLockMode::DoNotLock, false);
}

void UBayConfirm::BuildTree()
{
	UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>();
	Message = MakeText(FBayStyle::FontBody, FBayStyle::Ink);
	Message->SetAutoWrapText(true);
	Message->SetJustification(ETextJustify::Center);
	UVerticalBoxSlot* MS = V->AddChildToVerticalBox(Message);
	MS->SetHorizontalAlignment(HAlign_Fill);
	MS->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Yes = MakeButton(LOCTEXT("ConfirmYes", "예"), FBayStyle::FontBody, [this]() { Finish(EBayConfirmChoice::Yes); });
	Alt = MakeButton(FText::GetEmpty(), FBayStyle::FontBody, [this]() { Finish(EBayConfirmChoice::Alt); });
	Alt->SetVisibility(ESlateVisibility::Collapsed);   // 세 갈래 (Setup3) 일 때만
	No = MakeButton(LOCTEXT("ConfirmNo", "아니요"), FBayStyle::FontBody, [this]() { Finish(EBayConfirmChoice::No); });
	for (UBayButton* B : { Yes.Get(), Alt.Get(), No.Get() })
	{
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(B);
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetPadding(FMargin(FBayStyle::Gap));
		Slots.Add(S);
	}
	UVerticalBoxSlot* RS = V->AddChildToVerticalBox(Row);
	RS->SetHorizontalAlignment(HAlign_Fill);
	WidgetTree->RootWidget = MakeMenuFrame(V, 440.f);
}

void UBayConfirm::Setup(const FText& InMessage, TFunction<void(bool)> InDone)
{
	if (Message) { Message->SetText(InMessage); }
	// 스택이 위젯을 다시 쓸 수 있다 — 세 갈래로 바꿔 둔 것을 되돌림
	if (Yes && Yes->Label) { Yes->Label->SetText(LOCTEXT("ConfirmYes", "예")); Yes->SetIsEnabled(true); }
	if (Alt) { Alt->SetVisibility(ESlateVisibility::Collapsed); }
	if (No && No->Label) { No->Label->SetText(LOCTEXT("ConfirmNo", "아니요")); }
	SetSlotRule(ESlateSizeRule::Fill);   // 두 갈래: 같은 너비
	Done = [D = MoveTemp(InDone)](EBayConfirmChoice C) { if (D) { D(C == EBayConfirmChoice::Yes); } };
}

void UBayConfirm::Setup3(const FText& InMessage, const FText& YesLabel, const FText& AltLabel, const FText& NoLabel, bool bYesEnabled, TFunction<void(EBayConfirmChoice)> InDone)
{
	if (Message) { Message->SetText(InMessage); }
	if (Yes && Yes->Label) { Yes->Label->SetText(YesLabel); Yes->SetIsEnabled(bYesEnabled); }
	if (Alt && Alt->Label) { Alt->Label->SetText(AltLabel); Alt->SetVisibility(ESlateVisibility::Visible); }
	if (No && No->Label) { No->Label->SetText(NoLabel); }
	// 세 갈래는 글 길이가 달라 같은 너비 (Fill) 로 나누면 긴 글 ("저장 안 하고 나가기") 이 단추 밖으로 넘친다 — 글 너비대로 (Auto), 창이 그만큼 넓어짐
	SetSlotRule(ESlateSizeRule::Automatic);
	Done = MoveTemp(InDone);
}

FText UBayConfirm::GetMessage() const
{
	return Message ? Message->GetText() : FText::GetEmpty();
}

void UBayConfirm::SetSlotRule(ESlateSizeRule::Type Rule)
{
	for (UHorizontalBoxSlot* S : Slots) { if (S) { S->SetSize(FSlateChildSize(Rule)); } }
}

bool UBayConfirm::NativeOnHandleBackAction()
{
	Finish(EBayConfirmChoice::No);
	return true;
}

void UBayConfirm::Finish(EBayConfirmChoice C)
{
	TFunction<void(EBayConfirmChoice)> D = MoveTemp(Done);
	Done = nullptr;
	DeactivateWidget();
	if (D) { D(C); }
}

#undef LOCTEXT_NAMESPACE
