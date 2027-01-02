#include "../Source/LarpsoulsCameraLab/Private/LSCameraFramingMath.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

using LS::CameraFraming::Offset;
using LS::CameraFraming::ComputeEyeOffset;
using LS::CameraFraming::Clamp;

namespace
{
int Checks = 0;
bool Equal(double A, double B) { return std::abs(A - B) < 1e-8; }
void Check(bool Condition, const char* Description)
{
    ++Checks;
    if (!Condition)
    {
        std::cerr << "FAIL: " << Description << '\n';
        std::exit(EXIT_FAILURE);
    }
}
void CheckPoint(Offset Point, Offset Expected, const char* Description)
{
    Check(Equal(Point.X, Expected.X) && Equal(Point.Y, Expected.Y) &&
        Equal(Point.Z, Expected.Z), Description);
}
}

int main()
{
    CheckPoint(ComputeEyeOffset({15, 0, 64}, 18, 42, 96), {-3, 0, 64}, "default");
    CheckPoint(ComputeEyeOffset({20, 8, 64}, 18, 42, 96), {2, 8, 64}, "existing offset");
    CheckPoint(ComputeEyeOffset({15, 0, 64}, 0, 42, 96), {15, 0, 64}, "exact rollback");
    CheckPoint(ComputeEyeOffset({99, -30, 150}, -5, 42, 96), {99, -30, 150}, "negative clamp");
    CheckPoint(ComputeEyeOffset({15, 0, 64}, 100, 42, 96), {-15, 0, 64}, "pullback clamp");
    CheckPoint(ComputeEyeOffset({15, 0, 64}, 18), {-3, 0, 64}, "generic pawn");
    CheckPoint(ComputeEyeOffset({15, 0, 64}, 18, 42, 30), {-3, 0, 64}, "invalid capsule");
    CheckPoint(ComputeEyeOffset({-200, 0, 0}, 30), {-200, 0, 0}, "legacy max bound");
    const Offset Pole = ComputeEyeOffset({0, 0, 96}, 18, 42, 96);
    Check(Pole.Z < 96 && Pole.X < 0 && Pole.X > -18, "polar projection");

    // Validate the same geometry for representative edited offsets and varied capsules.
    for (double Radius : {10.0, 20.0, 34.0, 42.0, 60.0})
    for (double Axis : {0.0, 8.0, 54.0, 100.0})
    for (double X = -100; X <= 100; X += 20)
    for (double Y = -100; Y <= 100; Y += 20)
    for (double Z = -140; Z <= 140; Z += 20)
    for (double Pullback : {1.0, 18.0, 30.0})
    {
        const Offset Result = ComputeEyeOffset({X, Y, Z}, Pullback, Radius, Radius + Axis);
        const double Inset = std::min(8.0, Radius * 0.5);
        const double Distance = std::hypot(Result.X, Result.Y, Result.Z - Clamp(Result.Z, -Axis, Axis));
        Check(Distance <= Radius - Inset + 1e-8, "point inside inset capsule");
        Check(std::hypot(Result.X, Result.Y, Result.Z) <= 200 + 1e-8, "maximum offset");
    }

    std::cout << Checks << " camera-framing checks passed\n";
}
