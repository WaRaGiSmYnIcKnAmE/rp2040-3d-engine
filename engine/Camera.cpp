#include "Camera.h"
Matrix4 Camera::getViewMatrix() const {
    auto m=(Matrix4::rotationX(rotation.x)*Matrix4::rotationY(rotation.y)*Matrix4::rotationZ(rotation.z)).transpose();
    auto t=m*(-position);
    m.data[0][3]=t.x;m.data[1][3]=t.y;m.data[2][3]=t.z;
    return m;
}
