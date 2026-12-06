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
	Yes = MakeButton(LOCTEXT("ConfirmYes", "예"), FBayStyle::FontBody, [this]() { Finish(true); });
	No = MakeButton(LOCTEXT("ConfirmNo", "아니요"), FBayStyle::FontBody, [this]() { Finish(false); });
	for (UBayButton* B : { Yes.Get(), No.Get() })
	{
		UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(B);
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetPadding(FMargin(FBayStyle::Gap));
	}
	UVerticalBoxSlot* RS = V->AddChildToVerticalBox(Row);
	RS->SetHorizontalAlignment(HAlign_Fill);
	WidgetTree->RootWidget = MakeMenuFrame(V, 440.f);
}

void UBayConfirm::Setup(const FText& InMessage, TFunction<void(bool)> InDone)
{
	if (Message) { Message->SetText(InMessage); }
	Done = MoveTemp(InDone);
}

FText UBayConfirm::GetMessage() const
{
	return Message ? Message->GetText() : FText::GetEmpty();
}

bool UBayConfirm::NativeOnHandleBackAction()
{
	Finish(false);
	return true;
}

void UBayConfirm::Finish(bool bYes)
{
	TFunction<void(bool)> D = MoveTemp(Done);
	Done = nullptr;
	DeactivateWidget();
	if (D) { D(bYes); }
}

#undef LOCTEXT_NAMESPACE
