// Fill out your copyright notice in the Description page of Project Settings.
// SANDBLOCKS_API

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SphereRainSpawner.generated.h"

UCLASS()
class SANDBLOCKS_API ASphereRainSpawner : public AActor
{
	GENERATED_BODY()

public:
	ASphereRainSpawner();

protected:
	virtual void BeginPlay() override;

	// How many spheres to spawn
	UPROPERTY(EditAnywhere, Category="Spawn")
	int32 Count = 10;

	// Forward offset from camera
	UPROPERTY(EditAnywhere, Category="Spawn")
	float ForwardOffset = 300.f;

	// Upward offset from camera
	UPROPERTY(EditAnywhere, Category="Spawn")
	float UpOffset = 300.f;

	// Lateral spacing to avoid overlap (centimeters)
	UPROPERTY(EditAnywhere, Category="Spawn")
	float HorizontalSpacing = 120.f;

	// Optional: scale the spheres (1,1,1 = default 1m diameter Sphere mesh)
	UPROPERTY(EditAnywhere, Category="Spawn")
	FVector SpawnScale = FVector(1.f, 1.f, 1.f);

	// Static mesh used for the spheres. Defaults to Engine Sphere in constructor.
	UPROPERTY(EditAnywhere, Category="Spawn")
	UStaticMesh* SphereMesh;

	// If true, will try to center the row around the camera’s right axis
	UPROPERTY(EditAnywhere, Category="Spawn")
	bool bCenterRow = true;

private:
	void SpawnSpheres();

	// Simple root
	UPROPERTY()
	USceneComponent* Root;
};
