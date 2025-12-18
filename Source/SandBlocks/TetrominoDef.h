#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "TetrominoDef.generated.h"

USTRUCT(BlueprintType)
struct FTetrominoDef : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FIntPoint> Offsets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ColorId = 0;
};
