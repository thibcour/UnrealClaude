// Copyright Natali Caggiano. MIT license; fork test fixture (lot 16).
#include "InputTestFixture.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Components/InputComponent.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"

AUCInputTestController::AUCInputTestController()
{
	bShowMouseCursor = true; bEnableClickEvents = true;
}

void AUCInputTestController::BeginPlay()
{
	Super::BeginPlay();
	// Top-down view from the map's camera, if any.
	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It) { SetViewTarget(*It); break; }
	FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); SetInputMode(Mode);
	// Enhanced Input action created at run time, so the test needs no asset.
	ClearAction = NewObject<UInputAction>(this, TEXT("IA_UCToutSupprimer")); ClearAction->ValueType = EInputActionValueType::Boolean;
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_UCInputTest")); Mapping->MapKey(ClearAction, EKeys::K);
	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer())) Sub->AddMappingContext(Mapping, 0);
	// Lot 16 (Q2): show the UI built through widget_blueprint, if it exists.
	if (UClass* UIClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/UI/WBP_UCTest.WBP_UCTest_C")))
		if (UUserWidget* UI = CreateWidget<UUserWidget>(this, UIClass))
		{
			UI->AddToViewport();
			if (UButton* B = Cast<UButton>(UI->WidgetTree->FindWidget(TEXT("BoutonPoser")))) B->OnClicked.AddDynamic(this, &AUCInputTestController::OnPlaceButton);
			if (UEditableTextBox* E = Cast<UEditableTextBox>(UI->WidgetTree->FindWidget(TEXT("ChampNom")))) E->OnTextCommitted.AddDynamic(this, &AUCInputTestController::OnNameCommitted);
			UE_LOG(LogTemp, Display, TEXT("UCInputTest: interface WBP_UCTest affichée"));
		}
}

void AUCInputTestController::OnPlaceButton() { UE_LOG(LogTemp, Display, TEXT("UCInputTest: bouton BoutonPoser cliqué")); PlaceAt(FVector(0, 300, 0)); }
void AUCInputTestController::OnNameCommitted(const FText& Text, ETextCommit::Type Method) { UE_LOG(LogTemp, Display, TEXT("UCInputTest: nom saisi = %s"), *Text.ToString()); }

void AUCInputTestController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AUCInputTestController::Place);
	InputComponent->BindKey(EKeys::Delete, IE_Pressed, this, &AUCInputTestController::RemoveLast);
	InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AUCInputTestController::WheelUp);
	InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AUCInputTestController::WheelDown);
}

void AUCInputTestController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	// Read the Enhanced Input action value directly: works whatever input component class the project uses.
	if (UEnhancedPlayerInput* EI = Cast<UEnhancedPlayerInput>(PlayerInput); EI && ClearAction)
	{
		const bool bDown = EI->GetActionValue(ClearAction).Get<bool>();
		if (bDown && !bClearWasDown) { for (AActor* A : Placed) if (IsValid(A)) A->Destroy(); Placed.Reset(); UE_LOG(LogTemp, Display, TEXT("UCInputTest: IA_UCToutSupprimer -> tout supprimé")); }
		bClearWasDown = bDown;
	}
}

void AUCInputTestController::Place()
{
	FHitResult Hit;
	if (!GetHitResultUnderCursor(ECC_Visibility, false, Hit)) { UE_LOG(LogTemp, Display, TEXT("UCInputTest: clic sans rien sous le curseur")); return; }
	PlaceAt(Hit.Location);
}

void AUCInputTestController::PlaceAt(const FVector& Location)
{
	const FHitResult Hit(nullptr, nullptr, Location, FVector::UpVector);
	// Requested name: if it is taken, the engine picks a free one instead of failing.
	FActorSpawnParameters P; P.Name = FName(TEXT("UCInputPlaced"), ++Counter); P.NameMode = FActorSpawnParameters::ESpawnActorNameMode::Requested;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Hit.Location + FVector(0, 0, 50 * NextScale), FRotator::ZeroRotator, P);
	if (!A) return;
	A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	A->SetActorScale3D(FVector(NextScale)); A->Tags.Add(TEXT("UCInputPlaced"));
	Placed.Add(A);
	UE_LOG(LogTemp, Display, TEXT("UCInputTest: objet posé %s à %s, échelle %.2f"), *A->GetName(), *Hit.Location.ToString(), NextScale);
}

void AUCInputTestController::RemoveLast()
{
	while (!Placed.IsEmpty() && !IsValid(Placed.Last())) Placed.Pop();
	if (Placed.IsEmpty()) return;
	AActor* A = Placed.Pop(); UE_LOG(LogTemp, Display, TEXT("UCInputTest: Delete -> %s supprimé"), *A->GetName()); A->Destroy();
}

AUCInputTestGameMode::AUCInputTestGameMode()
{
	PlayerControllerClass = AUCInputTestController::StaticClass();
	DefaultPawnClass = nullptr;
}
