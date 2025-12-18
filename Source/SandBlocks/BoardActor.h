// BoardActor.h
#pragma once

#include "CoreMinimal.h"
#include "PaperSprite.h"
#include "PaperSpriteComponent.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"
#include "NiagaraComponent.h"
#include "TetrominoDef.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
#include "NiagaraFunctionLibrary.h"
#include "BoardActor.generated.h"


// Forward declarations
class UInstancedStaticMeshComponent;
class UMaterialInterface;

// Your Enum and Struct must be declared in a way that C++ recognizes them.
// If you created them in the UE interface, ensure they're exposed via a header included here.
// Assuming they're created as Blueprint Types:

UENUM(BlueprintType)
enum class ESandState : uint8
{
	Empty UMETA(DisplayName = "Empty"),
	Sand UMETA(DisplayName = "Sand")
};

USTRUCT(BlueprintType)
struct FGridSandData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ESandState State = ESandState::Empty;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ColorIndex = -1; // -1 means no color assigned

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 InstanceIndex = -1;
};


UCLASS()
class SANDBLOCKS_API ABoardActor : public AActor
{
	GENERATED_BODY()

public:
	ABoardActor();

protected:
	virtual void BeginPlay() override;
	UFUNCTION(BlueprintCallable)
	void InitializeGrid();

public:
	// Grid dimensions and grain size
	UPROPERTY(EditAnywhere)
	int32 GridWidthBase = 100;
	UPROPERTY(EditAnywhere)
	int32 GridHeightBase = 240;
	UPROPERTY(EditAnywhere)
	float GrainSize = 10.0f; // size of a grain cube in cm

	UPROPERTY(EditAnywhere)
	int32 CurrentY = 0;

	// Sand step test state
	int32 PendingSandSteps = 0;
	FTimerHandle SandStepTimerHandle;	
	

	// Array of materials (blue, cyan, green, orange, purple, yellow)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grid")
	TArray<UMaterialInterface*> ColorMaterials;

	// One Instanced Static Mesh per color
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grid")
	TArray<UInstancedStaticMeshComponent*> ISMPerColor;

	// Grain data
	TArray<FGridSandData> Grid;
	bool bGridInitializedOnce = false;
	bool bSpawnedTestSand = false;	
	bool bHasSpawnedSand = false;

	// --- PAPER2D ADDITIONS ---
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Paper2D")
	UPaperSprite* GrainSprite;

	UPROPERTY()
	TArray<UPaperSpriteComponent*> PaperSpritePool;

	// === Niagara support for grid positions ==============================

	// Cached array of grid positions suitable for Niagara's Position Array
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sand|Niagara")
	TArray<FVector> NiagaraGridPositions;

	// Build / rebuild the NiagaraGridPositions array as a 2D grid
	UFUNCTION(BlueprintCallable, Category="Sand|Niagara")
	void BuildNiagaraGridPositions(bool bWorldSpace = false);

	// Lookup table from ColorIndex -> actual color for Niagara
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sand|Niagara")
	TArray<FLinearColor> ColorLUT;
	
	// Push the current NiagaraGridPositions into a Niagara component
	// (expects a User.PositionArray and User.PositionCount int, like in the blog)
	UFUNCTION(BlueprintCallable, Category="Sand|Niagara")
	void PushGridPositionsToNiagara(UNiagaraComponent* NiagaraComp,
									FName PositionArrayParam = TEXT("User.GrainsPositionArray"),
									FName CountParam        = TEXT("User.GrainsPositionCount")) const;
	
	UFUNCTION(BlueprintCallable, Category="Sand|Niagara")
	void PushGridColorsToNiagara(UNiagaraComponent* NiagaraComp);

	UFUNCTION(BlueprintCallable)
	void TestCodeGrid20By20();

	// === Second attempt for using ISM ============
	UFUNCTION(BlueprintCallable)
	void BuildISMGrid(int32 GridWidth = 126, int32 GridHeight = 84);
	UFUNCTION(BlueprintCallable)
	void BuildISMLines(int32 Width, int32 Height);
	UFUNCTION(BlueprintCallable)
	void BuildISMGridWithHole(int32 Width, int32 Height);
	UFUNCTION(BlueprintCallable)
	void BuildISMTetrominoFromData(UDataTable* TetrominoTable, const FString& TetrominoName, int32 BaseGridX,
	                               int32 BaseGridZ);
	FVector GridToLocal(int32 X, int32 Y) const;

	UFUNCTION(BlueprintCallable, Category="Sand")
	void ISMTestFall( UDataTable* TetrominoTable, const FString& TetrominoName, int32 BaseGridX, int32 BaseGridZ );

	UFUNCTION(BlueprintCallable, Category="Sand")
	void PerformTimedSandStep();
	
	UFUNCTION(BlueprintCallable, Category="Sand")
	bool SingleSandStepTest();
	int32 CountSandCells() const;

	
	// [Start] --- Series fall state ---
	UPROPERTY()
	UDataTable* SeriesTetrominoTable = nullptr;
	UPROPERTY()
	TArray<FName> SeriesTetrominoQueue;
	UPROPERTY()
	int32 SeriesIndex = 0;
	UPROPERTY()
	bool bSeriesActive = false;
	int32 SpawnTetrominoIntoGrid(UDataTable* TetrominoTable, const FName& TetrominoName, int32 BaseGridX,
	                             int32 BaseGridZ);
	void SpawnNextSeriesTetromino();
	UFUNCTION(BlueprintCallable, Category="Sand")
	void ISMTestSeriesFalls(UDataTable* TetrominoTable);
	
	int32 NoMoveStreak = 0;
	static constexpr int32 NoMoveStreakToSettle = 2; // 2–3 is enough
	// --- Series fall state --- [End]
	
	void StepSandSimulation();
	void MoveSandGrain(int32 FromX, int32 FromY, int32 ToX, int32 ToY);

	UFUNCTION(BlueprintCallable)
	void TetrominoFallTest();

	// Editable mesh reference from editor
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SandGrain")
	UStaticMesh* GrainMesh;

	// Editable material if needed
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SandGrain")
	UMaterialInterface* GrainMaterial;	
	

	
private:
	int32 GetIndex(int32 X, int32 Y) const;
	FVector GridToWorld(int32 X, int32 Y) const;
	bool bIsInitializing;
	FTimerHandle GenerationTimerHandle;
	
	// === Second attempt for using ISM ============
	UInstancedStaticMeshComponent* ISMComponent;
	
};
