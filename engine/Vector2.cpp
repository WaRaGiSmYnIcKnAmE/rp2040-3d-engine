#include "Vector2.h"
#include <cmath>
Vector2 addVectors(const Vector2& a,const Vector2& b){return a+b;}
Vector2 subVectors(const Vector2& a,const Vector2& b){return a-b;}
Vector2 multiplyVectorByScalar(const Vector2& a,float s){return a*fixedFromFloat(s);}
Vector2 normalizeVector(const Vector2& a){float x,y;a.toFloat(x,y);float l=std::sqrt(x*x+y*y);return l>0?Vector2(x/l,y/l):a;}
int32_t scalarProduct(const Vector2& a,const Vector2& b){return fixedClamp(fixedProduct(a.x,b.x)+fixedProduct(a.y,b.y));}
