#include "ShiftStageLight.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Polys.h"
#include "ProceduralMeshComponent.h"
#include "ShiftPuzzleSubsystem.h"
#include "ShiftStack.h"

namespace
{
    using FShadowPlanes = TArray<FPlane, TInlineAllocator<9>>;

    // Everything behind the near faces and inside the silhouette of the box is in shadow.
    FShadowPlanes MakeShadow(const FVector& Lens, const FBox& Box)
    {
        FShadowPlanes Planes;
        bool FacingLens[3][2];
        for (int Axis = 0; Axis < 3; ++Axis)
        {
            FacingLens[Axis][0] = Lens[Axis] < Box.Min[Axis];
            FacingLens[Axis][1] = Lens[Axis] > Box.Max[Axis];
            for (int Side = 0; Side < 2; ++Side)
            {
                if (FacingLens[Axis][Side])
                {
                    FVector Normal = FVector::ZeroVector;
                    Normal[Axis] = Side ? 1.0 : -1.0;
                    Planes.Emplace(Side ? Box.Max : Box.Min, Normal);
                }
            }
        }
        for (int A = 0; A < 3; ++A)
        {
            const int B = (A + 1) % 3;
            for (int SideA = 0; SideA < 2; ++SideA)
            {
                for (int SideB = 0; SideB < 2; ++SideB)
                {
                    if (FacingLens[A][SideA] == FacingLens[B][SideB])
                    {
                        continue;
                    }
                    FVector Normal = FVector::ZeroVector;
                    Normal[A] = (SideB ? Box.Max[B] : Box.Min[B]) - Lens[B];
                    Normal[B] = Lens[A] - (SideA ? Box.Max[A] : Box.Min[A]);
                    Normal.Normalize();
                    if (FVector::DotProduct(Normal, Box.GetCenter() - Lens) > 0.0)
                    {
                        Normal = -Normal;
                    }
                    Planes.Emplace(Lens, Normal);
                }
            }
        }
        return Planes;
    }

    // Keep the exterior pieces of a cone face and discard only the intersection.
    bool SubtractShadow(const FPoly& Face, const FShadowPlanes& Planes, TArray<FPoly>& Lit)
    {
        FPoly Inside = Face;
        const int32 FirstPiece = Lit.Num();
        for (const FPlane& Plane : Planes)
        {
            FPoly Outside, Back;
            const int32 Side = Inside.SplitWithPlaneFast(Plane, &Outside, &Back);
            if (Side == SP_Front)
            {
                Lit.SetNum(FirstPiece, EAllowShrinking::No);
                Lit.Add(Face);
                return false;
            }
            if (Side == SP_Split)
            {
                Lit.Add(MoveTemp(Outside));
                Inside = MoveTemp(Back);
            }
        }
        return true;
    }

    bool BuildLitCone(const FTransform& Transform, const TArray<FBox>& Blockers, FProcMeshSection& Section)
    {
        const FVector Lens = Transform.GetLocation();
        TArray<FShadowPlanes> Shadows;
        for (const FBox& Box : Blockers)
        {
            Shadows.Add(MakeShadow(Lens, Box));
        }
        // Same open, 32-sided unit mesh and longitudinal UVs as SM_BeamCone.
        constexpr int Sides = 32;
        bool bCut = false;
        for (int Side = 0; Side < Sides; ++Side)
        {
            const double Angle = Side * UE_TWO_PI / Sides;
            const double NextAngle = (Side + 1) * UE_TWO_PI / Sides;
            const FVector Rim(100, 100 * FMath::Cos(Angle), 100 * FMath::Sin(Angle));
            const FVector Next(100, 100 * FMath::Cos(NextAngle), 100 * FMath::Sin(NextAngle));
            FPoly Face;
            Face.Vertices = {FVector3f(Lens), FVector3f(Transform.TransformPosition(Rim)), FVector3f(Transform.TransformPosition(Next))};
            TArray<FPoly> Lit = {Face};
            for (const FShadowPlanes& Shadow : Shadows)
            {
                TArray<FPoly> Remaining;
                for (const FPoly& Piece : Lit)
                {
                    bCut |= SubtractShadow(Piece, Shadow, Remaining);
                }
                Lit = MoveTemp(Remaining);
            }
            for (const FPoly& Piece : Lit)
            {
                const int32 First = Section.ProcVertexBuffer.Num();
                for (const FVector3f& Point : Piece.Vertices)
                {
                    FProcMeshVertex& Vertex = Section.ProcVertexBuffer.AddDefaulted_GetRef();
                    Vertex.Position = Transform.InverseTransformPosition(FVector(Point));
                    const double Depth = Vertex.Position.X / 100.0;
                    const FVector CrossSection = Depth > 0.00001 ? Vertex.Position / Depth : (Rim + Next) * 0.5;
                    const double Across = FVector::DotProduct(CrossSection - Rim, Next - Rim) / (Next - Rim).SizeSquared();
                    Vertex.Normal = FVector(100, -CrossSection.Y, -CrossSection.Z).GetSafeNormal();
                    Vertex.UV0 = FVector2D((Side + Across) / Sides, 1.0 - Depth);
                    Section.SectionLocalBox += Vertex.Position;
                }
                for (int32 I = 2; I < Piece.Vertices.Num(); ++I)
                {
                    Section.ProcIndexBuffer.Append({uint32(First), uint32(First + I), uint32(First + I - 1)});
                }
            }
        }
        return bCut;
    }
}

void AShiftStageLight::UpdateBeamShadow()
{
    const UShiftPuzzleSubsystem* Puzzle = UShiftPuzzleSubsystem::Get(this);
    if (!Puzzle || !Beam->GetStaticMesh())
    {
        return;
    }
    TArray<FBox> Blockers;
    for (const TWeakObjectPtr<AShiftStack>& Entry : Puzzle->GetStacks())
    {
        const AShiftStack* Stack = Entry.Get();
        if (Stack && Stack->IsSolid() && Stack->ActorHasTag(TEXT("ShiftShade")))
        {
            const FBox Box = Stack->Box->Bounds.GetBox();
            if (Beam->Bounds.GetBox().Intersect(Box))
            {
                Blockers.Add(Box);
            }
        }
    }
    const FTransform Transform = Beam->GetComponentTransform();
    if (PreviousBlockers == Blockers && (Blockers.IsEmpty() || Transform.Equals(PreviousBeamTransform)))
    {
        return;
    }
    PreviousBlockers = MoveTemp(Blockers);
    PreviousBeamTransform = Transform;
    FProcMeshSection Section;
    const bool bClipped = !PreviousBlockers.IsEmpty() && BuildLitCone(Transform, PreviousBlockers, Section);
    if (bClipped && !ClippedBeam)
    {
        ClippedBeam = NewObject<UProceduralMeshComponent>(this, NAME_None, RF_Transient);
        ClippedBeam->SetupAttachment(Beam);
        ClippedBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ClippedBeam->SetCanEverAffectNavigation(false);
        ClippedBeam->SetCastShadow(false);
        ClippedBeam->RegisterComponent();
    }
    if (bClipped && !Section.ProcIndexBuffer.IsEmpty())
    {
        ClippedBeam->SetMaterial(0, Beam->GetMaterial(0));
        ClippedBeam->SetProcMeshSection(0, Section);
    }
    if (ClippedBeam)
    {
        ClippedBeam->SetVisibility(bClipped && !Section.ProcIndexBuffer.IsEmpty());
    }
    Beam->SetVisibility(!bClipped);
}
