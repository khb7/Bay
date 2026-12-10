// ui-02 t4 — 해변 목록 (Menu 층, 설계 §5): 줄마다 [썸네일 · 이름 · 마지막 플레이 · 시뮬 시각] (고르면 불러와 플레이) + [삭제] (확인창 → .bay · .bak · .tmp 지움).
//   못 여는 해변 (깨짐 · 다른 버전) 은 보이되 꺼짐 + 이유, 직전 저장에서 살린 것은 표시. 아래 [새 해변] → 새 해변 화면. Back (Esc · B) = 닫기 (타이틀)
#pragma once

#include "CoreMinimal.h"
#include "BayStyle.h"
#include "BaySaveFiles.h"
#include "BayBeachList.generated.h"

class UVerticalBox;
class UTexture2D;

UCLASS()
class UBayBeachList : public UBayWidget
{
	GENERATED_BODY()

public:
	UBayBeachList(const FObjectInitializer& ObjectInitializer);
	/** 목록을 파일에서 다시 읽어 줄을 다시 만듦 */
	void Refresh();
	// 시험용
	int32 NumRows() const { return Rows.Num(); }
	UBayButton* GetRowButton(int32 i) const { return Rows.IsValidIndex(i) ? Rows[i].Button.Get() : nullptr; }
	UBayButton* GetRowDelete(int32 i) const { return Rows.IsValidIndex(i) ? Rows[i].Delete.Get() : nullptr; }
	UTexture2D* GetRowThumb(int32 i) const { return Rows.IsValidIndex(i) ? Rows[i].Thumb.Get() : nullptr; }
	const FBaySaveHeader* GetRowHeader(int32 i) const { return Rows.IsValidIndex(i) ? &Rows[i].H : nullptr; }
	FText GetRowStatus(int32 i) const;
	UBayButton* GetNewBeach() const { return NewBeach; }

protected:
	virtual void BuildTree() override;
	virtual void NativeOnActivated() override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

private:
	struct FRow
	{
		FBaySaveHeader H;
		TWeakObjectPtr<UBayButton> Button, Delete;
		TWeakObjectPtr<UTexture2D> Thumb;
		TWeakObjectPtr<UBayText> Status;
	};
	TArray<FRow> Rows;
	UPROPERTY() TObjectPtr<UVerticalBox> RowsBox = nullptr;
	UPROPERTY() TObjectPtr<UBayButton> NewBeach = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Thumbs;   // 줄 썸네일 (GC 지킴)
	UPROPERTY() TArray<TObjectPtr<UBayButton>> RowButtons;
};
