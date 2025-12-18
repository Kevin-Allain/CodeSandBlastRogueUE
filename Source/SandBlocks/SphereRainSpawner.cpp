#include "SphereRainSpawner.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/CollisionProfile.h"
#include "UObject/ConstructorHelpers.h"

ASphereRainSpawner::ASphereRainSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Default to Engine basic sphere if you don't assign one in the editor
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAsset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereAsset.Succeeded())
	{
		SphereMesh = SphereAsset.Object;
	}
}

void ASphereRainSpawner::BeginPlay()
{
	Super::BeginPlay();
	// SpawnSpheres();
}

void ASphereRainSpawner::SpawnSpheres()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogTemp, Warning, TEXT("No world available."));
		return;
	}

	// Get player camera. If missing (e.g., editor preview w/o player), fall back to spawner transform.
	FVector CamLoc = GetActorLocation();
	FRotator CamRot = GetActorRotation();

	if (APlayerCameraManager* CamMgr = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		CamLoc = CamMgr->GetCameraLocation();
		CamRot = CamMgr->GetCameraRotation();
	}

	const FVector Forward = CamRot.Vector();
	const FVector Right   = CamRot.RotateVector(FVector::RightVector);
	const FVector Up      = CamRot.RotateVector(FVector::UpVector);

	// Base position: forward and up from camera
	const FVector Base = CamLoc + Forward * ForwardOffset + Up * UpOffset;

	// Pre-calc lateral center offset
	const float HalfSpan = bCenterRow ? (HorizontalSpacing * (Count - 1) * 0.5f) : 0.f;

	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	for (int32 i = 0; i < Count; ++i)
	{
		const float Lateral = (HorizontalSpacing * i) - HalfSpan;
		const FVector SpawnLoc = Base + Right * Lateral;

		// Rotation isn't critical for spheres, but keep it aligned to camera for consistency
		const FTransform Xform(CamRot, SpawnLoc, SpawnScale);

		// Spawn a StaticMeshActor and configure as a physics sphere
		AStaticMeshActor* SMA = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Xform, Params);
		if (!SMA) { continue; }

		UStaticMeshComponent* MC = SMA->GetStaticMeshComponent();
		if (!MC)
		{
			SMA->Destroy();
			continue;
		}

		if (SphereMesh)
		{
			MC->SetStaticMesh(SphereMesh);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("SphereMesh is null; assign one in Details or ensure constructor found the Engine Sphere."));
		}

		// Ensure it's movable, simulates physics, and has collision
		MC->SetMobility(EComponentMobility::Movable);
		MC->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
		MC->SetSimulatePhysics(true);
		MC->SetEnableGravity(true);
		MC->WakeAllRigidBodies();

		SMA->SetActorEnableCollision(true);
	}
}
