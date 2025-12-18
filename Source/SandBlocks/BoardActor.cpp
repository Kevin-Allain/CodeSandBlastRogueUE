#include "BoardActor.h"
#include "TimerManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "TetrominoDef.h"
#include "Kismet/KismetMathLibrary.h"
#include "UObject/ConstructorHelpers.h"

// Sets default values
ABoardActor::ABoardActor()
{
	PrimaryActorTick.bCanEverTick = false;
	// Add a boolean to block interaction during initialization
	bIsInitializing = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// Initialize default values
	GridWidthBase = 100;     
	GridHeightBase = 240;
	GrainSize = 10.0f;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		GrainMesh = CubeMesh.Object;
	}
	// ---- Initialize ColorLUT (example: 7 colors like your materials) ----
	ColorLUT.Empty();
	ColorLUT.Add(FLinearColor::Red);
	ColorLUT.Add(FLinearColor::Blue);
	ColorLUT.Add(FLinearColor::Green);	
	ColorLUT.Add(FLinearColor(.2f, 0.9f, .9f)); // Cyan
	ColorLUT.Add(FLinearColor(1.0f, 0.5f, 0.0f)); // Orange
	ColorLUT.Add(FLinearColor(1.0f, .0f, 1.0f)); // Purple
	ColorLUT.Add(FLinearColor::Yellow);
	
	// === Second attempt for using ISM ============
	ISMComponent = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ISM_GrainGrid"));
	ISMComponent->SetupAttachment(RootComponent);
	ISMComponent->NumCustomDataFloats = 3; // RGB per instance
	ISMComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Incremental grain generation in BeginPlay
void ABoardActor::BeginPlay()
{
	Super::BeginPlay();
	UE_LOG(LogTemp, Warning, TEXT("[BeginPlay] BoardActor %s BeginPlay (bHasSpawnedSand=%d)"),
		   *GetName(), bHasSpawnedSand ? 1 : 0);

	// If sand already exists (spawned pre-BeginPlay), don't wipe it.
	if (!bHasSpawnedSand)
	{
		InitializeGrid();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[BeginPlay] Skipping InitializeGrid to preserve spawned sand."));
	}
	
	ISMPerColor.Empty();

	for (int32 i = 0; i < ColorMaterials.Num(); ++i)
	{
		auto* ISM = NewObject<UInstancedStaticMeshComponent>(this);
		ISM->RegisterComponent();
		ISM->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		ISM->SetStaticMesh(GrainMesh);
		if (ColorMaterials.IsValidIndex(i) && ColorMaterials[i])
		{
			ISM->SetMaterial(0, ColorMaterials[i]);
		}
		ISM->PreAllocateInstancesMemory(GridWidthBase * GridHeightBase);
		ISMPerColor.Add(ISM);
	}
	
	// Reset CurrentY for incremental generation
	CurrentY = 0;
}

void ABoardActor::InitializeGrid()
{
	UE_LOG(LogTemp, Warning, TEXT("[InitializeGrid] Clearing grid. GridWidthBase=%d GridHeightBase=%d"),
		   GridWidthBase, GridHeightBase);

	Grid.SetNum(GridWidthBase * GridHeightBase);
	for (FGridSandData& Cell : Grid)
	{
		Cell.State = ESandState::Empty;
		Cell.ColorIndex = -1;
		Cell.InstanceIndex = -1;
	}
}

int32 ABoardActor::GetIndex(int32 X, int32 Y) const
{
	return Y * GridWidthBase + X;
}

FVector ABoardActor::GridToWorld(int32 X, int32 Y) const
{
	// Bottom-left anchored (not centered like before)
	const float WorldX = X * GrainSize + GrainSize * 0.5f;
	const float WorldZ = Y * GrainSize + GrainSize * 0.5f;
	const float ActorY = GetActorLocation().Y;  // preserve board's Y-position
	return FVector(WorldX, ActorY, WorldZ);  // Y=0 for now, actor placed at Y=-700
}

// [DISREGARDED]
void ABoardActor::BuildNiagaraGridPositions(bool bWorldSpace /*=false*/)
{
	UE_LOG(LogTemp, Warning, TEXT("[BuildNiagaraGridPositions] Pushing grid positions to Niagara, total = %d"),
	       GridWidthBase * GridHeightBase);
	
    const int32 NumCells = GridWidthBase * GridHeightBase;

    NiagaraGridPositions.Reset(NumCells);
    NiagaraGridPositions.Reserve(NumCells);

    const float HalfSize = GrainSize * 0.5f;

    for (int32 Y = 0; Y < GridWidthBase; ++Y)
    {
        for (int32 X = 0; X < GridWidthBase; ++X)
        {
            // Bottom-left anchored grid, each point at the centre of a cell
            // const float LocalX = X * GrainSize + HalfSize;
            // const float LocalZ = Y * GrainSize + HalfSize;
        	// const float Padding = 25.0f; // Add a small buffer
        	// const float Padding = 0.1f; // Add a small buffer
        	const float Padding = 0.0f; // Add a small buffer
        	const float LocalX = X * (GrainSize + Padding) + HalfSize;
        	const float LocalZ = Y * (GrainSize + Padding) + HalfSize;        	

            FVector LocalPos(LocalX, 0.0f, LocalZ);

            if (bWorldSpace)
            {
                const FVector WorldPos = GetActorTransform().TransformPosition(LocalPos);
                NiagaraGridPositions.Add(WorldPos);
            }
            else
            {
                // Niagara component attached to this actor will treat this as local space
                NiagaraGridPositions.Add(LocalPos);
            }
        }
    }

    UE_LOG(LogTemp, Log, TEXT("BuildNiagaraGridPositions: built %d positions (%d x %d)"),
           NiagaraGridPositions.Num(), GridWidthBase, GridWidthBase);
}

// [DISREGARDED]
void ABoardActor::PushGridPositionsToNiagara(
    UNiagaraComponent* NiagaraComp,
    FName PositionArrayParam,
    FName CountParam) const
{
	UE_LOG(LogTemp, Warning, TEXT("Pushing grid positions to Niagara, total = %d"),
	   GridWidthBase * GridHeightBase);

    if (!NiagaraComp)
    {
        UE_LOG(LogTemp, Warning, TEXT("[PushGridPositionsToNiagara] PushGridPositionsToNiagara: NiagaraComp is null"));
        return;
    }

    if (NiagaraGridPositions.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("PushGridPositionsToNiagara: NiagaraGridPositions is empty – call BuildNiagaraGridPositions first."));
        return;
    }

    // This mirrors the blog’s Blueprint "Niagara Set Position Array" node
    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayPosition(
        NiagaraComp,
        PositionArrayParam,
        NiagaraGridPositions
    );

    // And this mirrors the "Set Niagara Variable (Int32)" for PositionCount
    NiagaraComp->SetVariableInt(CountParam, NiagaraGridPositions.Num());

    UE_LOG(LogTemp, Log, TEXT("Pushed %d grid positions to Niagara (%s / %s)"),
           NiagaraGridPositions.Num(),
           *PositionArrayParam.ToString(),
           *CountParam.ToString());
}

// [DISREGARDED]
void ABoardActor::PushGridColorsToNiagara(UNiagaraComponent* NiagaraComp)
{
    if (!NiagaraComp) return;

    TArray<FLinearColor> NiagaraColors;
    NiagaraColors.Reserve(GridWidthBase * GridHeightBase);

    for (int32 y = 0; y < GridWidthBase; ++y)
    {
        for (int32 x = 0; x < GridWidthBase; ++x)
        {
            const int32 Index = GetIndex(x, y);

            // Example: map your ColorIndex 0..N-1 to some FLinearColor table
            const int32 ColorIndex = Grid[Index].ColorIndex;
            FLinearColor C = ColorLUT.IsValidIndex(ColorIndex)
                             ? ColorLUT[ColorIndex]
                             : FLinearColor::White;

            NiagaraColors.Add(C);
        }
    }

    UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayColor(
        NiagaraComp,
        FName(TEXT("User.GrainsColorArray")),   // EXACTLY matches the parameter name
        NiagaraColors
    );
}

// [DISREGARDED]
void ABoardActor::TestCodeGrid20By20()
{
	GridWidthBase = 84; // was 20, changed for performance test
	GridWidthBase = 126; // was 20, changed for performance test
	GrainSize = 10.0f;

	// Clear & prepare
	NiagaraGridPositions.Reset();
	ColorLUT.Reset();
	Grid.Reset();

	// Prepare color lookup table (3 colors)
	ColorLUT.Add(FLinearColor::Red);
	ColorLUT.Add(FLinearColor::Green);
	ColorLUT.Add(FLinearColor::Blue);

	// Fill dummy grid
	Grid.SetNum(GridWidthBase * GridHeightBase);

	for (int32 y = 0; y < GridWidthBase; ++y)
	{
		for (int32 x = 0; x < GridWidthBase; ++x)
		{
			const int32 Index = GetIndex(x, y);
			Grid[Index].ColorIndex = (x + y) % ColorLUT.Num(); // cycle color
		}
	}

	// Rebuild positions
	BuildNiagaraGridPositions(false);
}




// === Second attempt for using ISM ============ WORKING
void ABoardActor::BuildISMGrid(int32 GridWidth, int32 GridHeight)
{
	if (!GrainMesh)
	{
		UE_LOG(LogTemp, Error, TEXT("[BuildISMGrid] GrainMesh is not assigned."));
		return;
	}

	ISMComponent->ClearInstances();
	ISMComponent->SetStaticMesh(GrainMesh);

	if (GrainMaterial)
	{
		ISMComponent->SetMaterial(0, GrainMaterial);
	}

	const float HalfSize = GrainSize * 0.5f;
	// const float Spacing = 0.5f; // distance between grains to avoid overlaps
	const float Spacing = 0.0f; // distance between grains to avoid overlaps

	for (int32 Z = 0; Z < GridHeight; ++Z)
	{
		for (int32 X = 0; X < GridWidth; ++X)
		{
			// Lay flat in X–Z space (Y=0)
			const float PosX = X * (GrainSize + Spacing) + HalfSize;
			const float PosZ = Z * (GrainSize + Spacing) + HalfSize;
			const FVector Location = FVector(PosX, 0.0f, PosZ);

			FTransform Transform;
			Transform.SetLocation(Location);
			Transform.SetScale3D(FVector(GrainSize * 0.01f));  // Convert cm to Unreal scale

			const int32 InstanceIndex = ISMComponent->AddInstance(Transform);

			// const FLinearColor RandomColor = FLinearColor::MakeRandomColor();
			FLinearColor Color = ColorLUT[(X + Z) % ColorLUT.Num()];
			// TArray<float> CustomData = { RandomColor.R, RandomColor.G, RandomColor.B };
			TArray<float> CustomData = { Color.R, Color.G, Color.B };

			ISMComponent->SetCustomData(InstanceIndex, CustomData);
		}
	}
	
	ISMComponent->MarkRenderStateDirty();

	UE_LOG(LogTemp, Log, TEXT("[BuildISMGrid] Created %d instances (%d x %d)"),
		GridWidth * GridHeight, GridWidth, GridHeight);
}

void ABoardActor::BuildISMLines(int32 Width, int32 Height)
{
	if (!GrainMesh || ColorLUT.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BuildISMLines] Missing GrainMesh or ColorLUT"));
		return;
	}

	ISMComponent->ClearInstances();
	ISMComponent->SetStaticMesh(GrainMesh);

	if (GrainMaterial)
	{
		ISMComponent->SetMaterial(0, GrainMaterial);
	}

	const float HalfSize = GrainSize * 0.5f;
	const float Spacing = 0.0f;

	const int32 NumColors   = ColorLUT.Num();
	const int32 RowsPerColor = FMath::Max(1, Height / NumColors);

	for (int32 Z = 0; Z < Height; ++Z)
	{
		// HARD color bands
		int32 ColorIndex = Z / RowsPerColor;
		ColorIndex = FMath::Clamp(ColorIndex, 0, NumColors - 1);

		const FLinearColor RowColor = ColorLUT[ColorIndex];

		for (int32 X = 0; X < Width; ++X)
		{
			const float PosX = X * (GrainSize + Spacing) + HalfSize;
			const float PosZ = Z * (GrainSize + Spacing) + HalfSize;

			FTransform Transform;
			Transform.SetLocation(FVector(PosX, 0.0f, PosZ));
			Transform.SetScale3D(FVector(GrainSize * 0.01f));

			const int32 InstanceIndex = ISMComponent->AddInstance(Transform);

			// RGB per-instance custom data
			ISMComponent->SetCustomDataValue(InstanceIndex, 0, RowColor.R, false);
			ISMComponent->SetCustomDataValue(InstanceIndex, 1, RowColor.G, false);
			ISMComponent->SetCustomDataValue(InstanceIndex, 2, RowColor.B, false);
		}
	}

	ISMComponent->MarkRenderStateDirty();

	UE_LOG(LogTemp, Log,
		TEXT("[BuildISMLines] Created %d instances (%d x %d), %d rows per color"),
		Width * Height, Width, Height, RowsPerColor);
}

void ABoardActor::BuildISMGridWithHole(int32 Width, int32 Height)
{
	if (!GrainMesh || ColorLUT.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BuildISMGridWithHole] Missing GrainMesh or ColorLUT"));
		return;
	}

	ISMComponent->ClearInstances();
	ISMComponent->SetStaticMesh(GrainMesh);

	if (GrainMaterial)
	{
		ISMComponent->SetMaterial(0, GrainMaterial);
	}

	const float HalfSize = GrainSize * 0.5f;
	const float Spacing = 0.0f;

	// Define circular hole (radius in grid units, not cm)
	const float HoleRadiusGrains = 20.0f;

	const float CenterX = Width / 2.0f;
	const float CenterZ = Height / 2.0f;

	int32 TotalInstances = 0;

	for (int32 Z = 0; Z < Height; ++Z)
	{
		for (int32 X = 0; X < Width; ++X)
		{
			// Grid-space distance from center
			float Dist = FMath::Sqrt(FMath::Square(X - CenterX) + FMath::Square(Z - CenterZ));
			if (Dist < HoleRadiusGrains)
			{
				continue; // Inside hole, skip this cell
			}

			const float PosX = X * (GrainSize + Spacing) + HalfSize;
			const float PosZ = Z * (GrainSize + Spacing) + HalfSize;

			FTransform Transform;
			Transform.SetLocation(FVector(PosX, 0.0f, PosZ));
			Transform.SetScale3D(FVector(GrainSize * 0.01f));

			const int32 InstanceIndex = ISMComponent->AddInstance(Transform);

			// Basic color from LUT for visual variety
			const FLinearColor Color = ColorLUT[(X + Z) % ColorLUT.Num()];
			ISMComponent->SetCustomDataValue(InstanceIndex, 0, Color.R, false);
			ISMComponent->SetCustomDataValue(InstanceIndex, 1, Color.G, false);
			ISMComponent->SetCustomDataValue(InstanceIndex, 2, Color.B, false);

			++TotalInstances;
		}
	}

	ISMComponent->MarkRenderStateDirty();

	UE_LOG(LogTemp, Log, TEXT("[BuildISMGridWithHole] Created %d instances with center hole (radius %.1f grains)"),
		TotalInstances, HoleRadiusGrains);
}

void ABoardActor::BuildISMTetrominoFromData(UDataTable* TetrominoTable, const FString& TetrominoName, int32 BaseGridX, int32 BaseGridZ)
{
	if (!TetrominoTable || !GrainMesh || ColorLUT.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("[BuildISMTetrominoFromData] Invalid input or missing references."));
		return;
	}

	ISMComponent->ClearInstances();
	ISMComponent->SetStaticMesh(GrainMesh);
	ISMComponent->SetMaterial(0, GrainMaterial);

	UE_LOG(LogTemp, Warning, TEXT(
		"Tetromino table row struct: %s"),
		*TetrominoTable->GetRowStruct()->GetName()
	);	
	
	// Find the row matching the name
	FTetrominoDef* TetrominoDef =
		TetrominoTable->FindRow<FTetrominoDef>(
			FName(*TetrominoName),
			TEXT("Looking up Tetromino shape")
		);
	
	if (!TetrominoDef)
	{
		UE_LOG(LogTemp, Error, TEXT("[BuildISMTetrominoFromData] Tetromino name not found: %s"), *TetrominoName);
		return;
	}

	// Determine grain color from LUT
	int32 ColorIndex = TetrominoDef->ColorId % ColorLUT.Num();
	FLinearColor TetrominoColor = ColorLUT[ColorIndex];

	// Block dimensions: 7x7 grains
	const int32 BlockSize = 7;
	const float HalfSize = GrainSize * 0.5f;

	for (const FIntPoint& Offset : TetrominoDef->Offsets)
	{
		int32 BlockBaseX = BaseGridX + Offset.X * BlockSize;
		int32 BlockBaseZ = BaseGridZ + Offset.Y * BlockSize;

		for (int32 LocalZ = 0; LocalZ < BlockSize; ++LocalZ)
		{
			for (int32 LocalX = 0; LocalX < BlockSize; ++LocalX)
			{
				int32 GlobalX = BlockBaseX + LocalX;
				int32 GlobalZ = BlockBaseZ + LocalZ;

				// Position in world space (Y=0 for XZ layout)
				float PosX = GlobalX * GrainSize + HalfSize;
				float PosZ = GlobalZ * GrainSize + HalfSize;
				FVector Location(PosX, 0.0f, PosZ);

				FTransform Transform;
				Transform.SetLocation(Location);
				Transform.SetScale3D(FVector(GrainSize * 0.01f)); // scale from cm

				int32 InstanceIndex = ISMComponent->AddInstance(Transform);
				TArray<float> CustomData = { TetrominoColor.R, TetrominoColor.G, TetrominoColor.B };
				ISMComponent->SetCustomData(InstanceIndex, CustomData);
			}
		}
	}

	ISMComponent->MarkRenderStateDirty();
	UE_LOG(LogTemp, Log, TEXT("[BuildISMTetrominoFromData] Spawned Tetromino %s using color index %d"), *TetrominoName, ColorIndex);
}


// New attempt...

FVector ABoardActor::GridToLocal(int32 X, int32 Y) const
{
	const float Half = GrainSize * 0.5f;
	// Local space of the ISM component/actor: XZ plane, Y is “depth”
	return FVector(X * GrainSize + Half, 0.0f, Y * GrainSize + Half);
}


void ABoardActor::ISMTestFall(
	UDataTable* TetrominoTable,
	const FString& TetrominoName,
	int32 BaseGridX,
	int32 BaseGridZ)
{
	UE_LOG(LogTemp, Warning, TEXT("[ISMTestFall] Called"));

	// Hard reset for single-piece tests ONLY
	InitializeGrid();

	ISMComponent->ClearInstances();
	ISMComponent->SetStaticMesh(GrainMesh);
	if (GrainMaterial)
		ISMComponent->SetMaterial(0, GrainMaterial);

	const int32 Spawned =
		SpawnTetrominoIntoGrid(
			TetrominoTable,
			FName(*TetrominoName),
			BaseGridX,
			BaseGridZ);

	if (Spawned == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ISMTestFall] Nothing spawned."));
		return;
	}

	bIsInitializing = false;

	GetWorld()->GetTimerManager().ClearTimer(SandStepTimerHandle);
	GetWorld()->GetTimerManager().SetTimer(
		SandStepTimerHandle,
		this,
		&ABoardActor::PerformTimedSandStep,
		0.03f,
		true);
}

void ABoardActor::PerformTimedSandStep()
{
	const bool bMoved = SingleSandStepTest();

	if (bMoved)
	{
		NoMoveStreak = 0;
		return;
	}

	// no movement this tick
	NoMoveStreak++;

	if (NoMoveStreak < NoMoveStreakToSettle)
	{
		// don’t stop yet; avoid false “settled” on first tick
		return;
	}

	// Now we truly consider it settled
	NoMoveStreak = 0;
	GetWorld()->GetTimerManager().ClearTimer(SandStepTimerHandle);

	if (bSeriesActive)
	{
		SpawnNextSeriesTetromino();
	}
}


bool ABoardActor::SingleSandStepTest()
{
	if (!ISMComponent) return false;   // keep this, ISM must exist

	bool bAnyMoved = false;

	for (int32 Y = 1; Y < GridHeightBase; ++Y)
	{
		for (int32 X = 0; X < GridWidthBase; ++X)
		{
			const int32 Index = GetIndex(X, Y);
			FGridSandData& Cell = Grid[Index];

			if (Cell.State != ESandState::Sand)
				continue;

			const int32 BelowY = Y - 1;

			// Down
			if (Grid[GetIndex(X, BelowY)].State == ESandState::Empty)
			{
				MoveSandGrain(X, Y, X, BelowY);
				bAnyMoved = true;
				continue;
			}

			// Down-left
			if (X > 0 && Grid[GetIndex(X - 1, BelowY)].State == ESandState::Empty)
			{
				MoveSandGrain(X, Y, X - 1, BelowY);
				bAnyMoved = true;
				continue;
			}

			// Down-right
			if (X < GridWidthBase - 1 && Grid[GetIndex(X + 1, BelowY)].State == ESandState::Empty)
			{
				MoveSandGrain(X, Y, X + 1, BelowY);
				bAnyMoved = true;
				continue;
			}
		}
	}

	if (bAnyMoved)
	{
		ISMComponent->MarkRenderStateDirty();
	}
	return bAnyMoved;
}


int32 ABoardActor::CountSandCells() const
{
	int32 Count = 0;
	for (const FGridSandData& Cell : Grid)
	{
		if (Cell.State == ESandState::Sand)
		{
			++Count;
		}
	}
	return Count;
}


// [Start] --- Series fall state ---
static void GetRandomTetrominoNames(
	UDataTable* Table,
	int32 Count,
	TArray<FName>& OutNames)
{
	OutNames.Reset();

	if (!Table) return;

	TArray<FName> AllNames = Table->GetRowNames();
	if (AllNames.Num() == 0) return;

	for (int32 i = 0; i < Count; ++i)
	{
		const int32 RandIdx = FMath::RandRange(0, AllNames.Num() - 1);
		OutNames.Add(AllNames[RandIdx]);
	}
}

int32 ABoardActor::SpawnTetrominoIntoGrid(
	UDataTable* TetrominoTable,
	const FName& TetrominoName,
	int32 BaseGridX,
	int32 BaseGridZ)
{
	if (!TetrominoTable) return 0;

	FTetrominoDef* TetrominoDef =
		TetrominoTable->FindRow<FTetrominoDef>(
			TetrominoName,
			TEXT("SpawnTetrominoIntoGrid"));

	if (!TetrominoDef) return 0;

	const int32 ColorIndex = TetrominoDef->ColorId;
	const FLinearColor Color = ColorLUT[ColorIndex];

	constexpr int32 BlockSize = 7;
	int32 SpawnedCount = 0;

	for (const FIntPoint& Offset : TetrominoDef->Offsets)
	{
		const int32 BlockBaseX = BaseGridX + Offset.X * BlockSize;
		const int32 BlockBaseY = BaseGridZ + Offset.Y * BlockSize;

		for (int32 LocalY = 0; LocalY < BlockSize; ++LocalY)
		{
			for (int32 LocalX = 0; LocalX < BlockSize; ++LocalX)
			{
				const int32 X = BlockBaseX + LocalX;
				const int32 Y = BlockBaseY + LocalY;

				if (X < 0 || X >= GridWidthBase ||
					Y < 0 || Y >= GridHeightBase)
					continue;

				FGridSandData& Cell = Grid[GetIndex(X, Y)];

				// ❗ IMPORTANT: do not overwrite settled sand
				if (Cell.State != ESandState::Empty)
					continue;

				Cell.State = ESandState::Sand;
				Cell.ColorIndex = ColorIndex;

				FTransform LocalT;
				LocalT.SetLocation(GridToLocal(X, Y));
				LocalT.SetScale3D(FVector(GrainSize * 0.01f));

				const int32 InstIdx = ISMComponent->AddInstance(LocalT);
				Cell.InstanceIndex = InstIdx;

				ISMComponent->SetCustomDataValue(InstIdx, 0, Color.R, false);
				ISMComponent->SetCustomDataValue(InstIdx, 1, Color.G, false);
				ISMComponent->SetCustomDataValue(InstIdx, 2, Color.B, false);

				++SpawnedCount;
			}
		}
	}

	return SpawnedCount;
}


void ABoardActor::SpawnNextSeriesTetromino()
{
	if (!bSeriesActive || SeriesIndex >= SeriesTetrominoQueue.Num())
	{
		bSeriesActive = false;
		UE_LOG(LogTemp, Warning, TEXT("[ISMTestSeriesFalls] Series complete"));
		return;
	}

	const FName TetrominoName = SeriesTetrominoQueue[SeriesIndex++];
	const int32 BaseGridX = FMath::RandRange(0, 100);
	const int32 BaseGridZ = 0.75*GridHeightBase; // height to fall from

	const int32 Spawned =
		SpawnTetrominoIntoGrid(
			SeriesTetrominoTable,
			TetrominoName,
			BaseGridX,
			BaseGridZ);

	if (Spawned == 0)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Series] %s could not spawn (blocked)"),
			*TetrominoName.ToString());

		SpawnNextSeriesTetromino();
		return;
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Series] Spawned %s (%d grains)"),
		*TetrominoName.ToString(),
		Spawned);

	bIsInitializing = false;

	GetWorld()->GetTimerManager().ClearTimer(SandStepTimerHandle);
	GetWorld()->GetTimerManager().SetTimer(
		SandStepTimerHandle,
		this,
		&ABoardActor::PerformTimedSandStep,
		0.01f,
		true);
}


void ABoardActor::ISMTestSeriesFalls(UDataTable* TetrominoTable)
{
	if (!TetrominoTable || !ISMComponent) return;

	UE_LOG(LogTemp, Warning, TEXT("[ISMTestSeriesFalls] Starting series"));

	int32 numTestFalls = 100;
	
	// One-time reset
	InitializeGrid();
	ISMComponent->ClearInstances();
	ISMComponent->SetStaticMesh(GrainMesh);
	if (GrainMaterial)
		ISMComponent->SetMaterial(0, GrainMaterial);

	bSeriesActive = true;
	SeriesIndex = 0;
	SeriesTetrominoTable = TetrominoTable;

	GetRandomTetrominoNames(TetrominoTable, numTestFalls, SeriesTetrominoQueue);

	SpawnNextSeriesTetromino();
}


// --- Series fall state --- [End]


// === Work in progress: move grains of sand ====
void ABoardActor::StepSandSimulation()
{
	if (bIsInitializing || !ISMComponent) return;

	bool bAnyMoved = false;

	// Iterate from bottom to top, to avoid conflicts when moving down
	for (int32 Y = 1; Y < GridHeightBase; ++Y)
	{
		for (int32 X = 0; X < GridWidthBase; ++X)
		{
			const int32 Index = GetIndex(X, Y);
			FGridSandData& Cell = Grid[Index];

			if (Cell.State != ESandState::Sand)
				continue;

			// Try moving down
			int32 BelowY = Y - 1;
			int32 BelowIndex = GetIndex(X, BelowY);

			if (Grid[BelowIndex].State == ESandState::Empty)
			{
				MoveSandGrain(X, Y, X, BelowY);
				bAnyMoved = true;
				continue;
			}

			// Try left-down
			if (X > 0)
			{
				int32 LeftDownIndex = GetIndex(X - 1, BelowY);
				if (Grid[LeftDownIndex].State == ESandState::Empty)
				{
					MoveSandGrain(X, Y, X - 1, BelowY);
					bAnyMoved = true;
					continue;
				}
			}

			// Try right-down
			if (X < GridWidthBase - 1)
			{
				int32 RightDownIndex = GetIndex(X + 1, BelowY);
				if (Grid[RightDownIndex].State == ESandState::Empty)
				{
					MoveSandGrain(X, Y, X + 1, BelowY);
					bAnyMoved = true;
					continue;
				}
			}
		}
	}

	if (!bAnyMoved)
	{
		UE_LOG(LogTemp, Log, TEXT("[StepSandSimulation] No grains moved this frame."));
	}
}


void ABoardActor::MoveSandGrain(int32 FromX, int32 FromY, int32 ToX, int32 ToY)
{
	const int32 FromIndex = GetIndex(FromX, FromY);
	const int32 ToIndex = GetIndex(ToX, ToY);

	FGridSandData& FromCell = Grid[FromIndex];
	FGridSandData& ToCell = Grid[ToIndex];

	if (FromCell.State != ESandState::Sand || ToCell.State != ESandState::Empty)
		return;

	// Move data
	ToCell.State = ESandState::Sand;
	ToCell.ColorIndex = FromCell.ColorIndex;
	ToCell.InstanceIndex = FromCell.InstanceIndex;

	FromCell.State = ESandState::Empty;
	FromCell.ColorIndex = -1;
	FromCell.InstanceIndex = -1;

	// Update the ISM transform
	const FVector NewLocation = GridToWorld(ToX, ToY);
	FTransform NewTransform;
	NewTransform.SetLocation(NewLocation);
	NewTransform.SetScale3D(FVector(GrainSize * 0.01f));

	const FTransform LocalTransform = NewTransform.GetRelativeTransform(ISMComponent->GetComponentTransform());

	if (ToCell.InstanceIndex >= 0)
	{
		ISMComponent->UpdateInstanceTransform(ToCell.InstanceIndex, LocalTransform, false, true);
	}
}

void ABoardActor::TetrominoFallTest()
{
	InitializeGrid();
	ISMComponent->ClearInstances();

	const int32 StartX = GridWidthBase / 2;
	const int32 StartY = GridHeightBase - 5;

	TArray<FIntPoint> TetrominoBlocks = {
		{StartX, StartY},
		{StartX, StartY - 1},
		{StartX, StartY - 2},
		{StartX + 1, StartY - 2}
	};

	const int32 ColorIndex = 3; // pick one from ColorLUT

	for (const FIntPoint& P : TetrominoBlocks)
	{
		if (P.X >= 0 && P.X < GridWidthBase && P.Y >= 0 && P.Y < GridHeightBase)
		{
			const int32 Index = GetIndex(P.X, P.Y);
			Grid[Index].State = ESandState::Sand;
			Grid[Index].ColorIndex = ColorIndex;

			FTransform T;
			T.SetLocation(GridToWorld(P.X, P.Y));
			T.SetScale3D(FVector(GrainSize * 0.01f));

			const int32 InstanceIdx = ISMComponent->AddInstance(T);
			Grid[Index].InstanceIndex = InstanceIdx;

			const FLinearColor C = ColorLUT.IsValidIndex(ColorIndex)
				? ColorLUT[ColorIndex]
				: FLinearColor::White;

			TArray<float> CustomData = { C.R, C.G, C.B };
			ISMComponent->SetCustomData(InstanceIdx, CustomData);
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("Tetromino placed – now starting fall loop."));

	GetWorld()->GetTimerManager().SetTimer(
		GenerationTimerHandle,
		this,
		&ABoardActor::StepSandSimulation,
		0.05f,
		true
	);
}
