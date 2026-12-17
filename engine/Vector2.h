#pragma once
#include "Fixed.h"
struct Vector2 {
    int32_t x=0,y=0;
    constexpr Vector2() = default;
    constexpr Vector2(int32_t x,int32_t y):x(x),y(y){}
    Vector2(float x,float y):Vector2(fixedFromFloat(x),fixedFromFloat(y)){}
    Vector2 operator+(const Vector2& v) const { return {fixedClamp(int64_t(x)+v.x),fixedClamp(int64_t(y)+v.y)}; }
    Vector2 operator-(const Vector2& v) const { return {fixedClamp(int64_t(x)-v.x),fixedClamp(int64_t(y)-v.y)}; }
    Vector2 operator*(int32_t s) const { return {fixedMul(x,s),fixedMul(y,s)}; }
    Vector2& operator*=(int32_t s) { return *this=*this*s; }
    void toFloat(float& a,float& b) const { a=fixedToFloat(x); b=fixedToFloat(y); }
};
Vector2 addVectors(const Vector2&,const Vector2&);
Vector2 subVectors(const Vector2&,const Vector2&);
Vector2 multiplyVectorByScalar(const Vector2&,float);
Vector2 normalizeVector(const Vector2&);
int32_t scalarProduct(const Vector2&,const Vector2&);
