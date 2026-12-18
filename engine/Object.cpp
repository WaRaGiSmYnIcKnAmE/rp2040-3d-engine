#include "Object.h"
Matrix4 Object::getTransformationMatrix() const {
    Matrix4 m=Matrix4::rotationX(rotation.x)*Matrix4::rotationY(rotation.y)*Matrix4::rotationZ(rotation.z);
    const int32_t s[3]={scale.x,scale.y,scale.z};
    for(int i=0;i<3;i++) for(int j=0;j<3;j++) m.data[i][j]=fixedMul(m.data[i][j],s[j]);
    m.data[0][3]=position.x;m.data[1][3]=position.y;m.data[2][3]=position.z;
    return m;
}
