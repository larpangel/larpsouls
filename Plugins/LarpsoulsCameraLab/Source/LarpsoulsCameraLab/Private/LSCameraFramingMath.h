#pragma once

#include <cmath>

// Small engine-independent geometry shared by the UE placement and the tests.
namespace LS::CameraFraming
{
struct Offset
{
    double X, Y, Z;
};

inline double Clamp(double Value, double Low, double High)
{
    return Value < Low ? Low : (Value > High ? High : Value);
}

inline Offset ComputeEyeOffset(Offset Base, double PullbackCm,
    double CapsuleRadius = 0.0, double CapsuleHalfHeight = 0.0)
{
    // The caller supplies a finite, legacy-clamped eye offset.
    const double Pullback = Clamp(PullbackCm, 0.0, 30.0);
    if (Pullback == 0.0) return Base; // Exact compatibility for older custom placements.

    Base.X -= Pullback;
    const double OffsetLength = std::hypot(Base.X, Base.Y, Base.Z);
    if (OffsetLength > 200.0)
    {
        const double Scale = 200.0 / OffsetLength;
        Base = {Base.X * Scale, Base.Y * Scale, Base.Z * Scale};
    }

    // An upright capsule is a sphere swept along a vertical line segment.
    // Project the eye into its inset interior so the newly recessed eye
    // stays inside the player collision volume. No camera lag or input scaling.
    // This does not guarantee near-plane or animated-mesh clipping is absent.
    if (!std::isfinite(CapsuleRadius) || !std::isfinite(CapsuleHalfHeight) ||
        CapsuleRadius <= 0.0 || CapsuleHalfHeight < CapsuleRadius)
    {
        return Base; // Non-character/custom root: retain bounded offset behavior.
    }

    const double AxisHalfLength = CapsuleHalfHeight - CapsuleRadius;
    const double ClosestZ = Clamp(Base.Z, -AxisHalfLength, AxisHalfLength);
    const double DeltaZ = Base.Z - ClosestZ;
    const double Inset = Clamp(CapsuleRadius * 0.5, 0.0, 8.0);
    const double MaxDistance = CapsuleRadius - Inset;
    const double Distance = std::hypot(Base.X, Base.Y, DeltaZ);
    if (Distance > MaxDistance)
    {
        const double Scale = MaxDistance / Distance;
        return {Base.X * Scale, Base.Y * Scale, ClosestZ + DeltaZ * Scale};
    }
    return Base;
}
}
