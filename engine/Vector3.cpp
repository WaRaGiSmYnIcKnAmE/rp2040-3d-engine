#include "Vector3.h"
#include <cmath>
Vector3 addVectors(const Vector3& a, const Vector3& b) { return a+b; }
Vector3 subVectors(const Vector3& a, const Vector3& b) { return a-b; }
Vector3 multiplyVectorByScalar(const Vector3& a, int32_t scalar) { return a*scalar; }
Vector3 normalizeVector(const Vector3& a) {
    float x,y,z; a.toFloat(x,y,z);
    float length = std::sqrt(x*x+y*y+z*z);
    return length > 0 ? Vector3(x/length,y/length,z/length) : a;
}
int32_t scalarProduct(const Vector3& a, const Vector3& b) {
    return fixedClamp(fixedProduct(a.x,b.x)+fixedProduct(a.y,b.y)+fixedProduct(a.z,b.z));
}
