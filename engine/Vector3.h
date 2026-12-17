#pragma once
#include "Fixed.h"

struct Vector3 {
    int32_t x = 0, y = 0, z = 0;
    constexpr Vector3() = default;
    constexpr Vector3(int32_t x, int32_t y, int32_t z) : x(x), y(y), z(z) {}
    Vector3(float x, float y, float z) : Vector3(fixedFromFloat(x), fixedFromFloat(y), fixedFromFloat(z)) {}
    Vector3 operator-() const { return {fixedClamp(-int64_t(x)), fixedClamp(-int64_t(y)), fixedClamp(-int64_t(z))}; }
    Vector3 operator+(const Vector3& v) const { return {fixedClamp(int64_t(x)+v.x), fixedClamp(int64_t(y)+v.y), fixedClamp(int64_t(z)+v.z)}; }
    Vector3 operator-(const Vector3& v) const { return {fixedClamp(int64_t(x)-v.x), fixedClamp(int64_t(y)-v.y), fixedClamp(int64_t(z)-v.z)}; }
    // Scalar is Q16.16.
    Vector3 operator*(int32_t s) const { return {fixedMul(x,s),fixedMul(y,s),fixedMul(z,s)}; }
    Vector3& operator*=(int32_t s) { return *this = *this * s; }
    Vector3 operator*(const Vector3& v) const {
        return {fixedClamp(fixedProduct(y,v.z)-fixedProduct(z,v.y)),
                fixedClamp(fixedProduct(z,v.x)-fixedProduct(x,v.z)),
                fixedClamp(fixedProduct(x,v.y)-fixedProduct(y,v.x))};
    }
    Vector3& operator*=(const Vector3& v) { return *this = *this * v; }
    void toFloat(float& a, float& b, float& c) const { a=fixedToFloat(x); b=fixedToFloat(y); c=fixedToFloat(z); }
};
Vector3 addVectors(const Vector3&, const Vector3&);
Vector3 subVectors(const Vector3&, const Vector3&);
Vector3 multiplyVectorByScalar(const Vector3&, int32_t scalar);
Vector3 normalizeVector(const Vector3&);
int32_t scalarProduct(const Vector3&, const Vector3&);
