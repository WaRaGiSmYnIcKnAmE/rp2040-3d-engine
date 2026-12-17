#pragma once
#include "Matrix4.h"
class Camera {
public:
    Vector3 position,rotation;
    int32_t fieldOfView=60*FIXED_ONE,nearPlane=FIXED_ONE,farPlane=1000*FIXED_ONE;
    void setPosition(const Vector3& p){position=p;}
    void setRotation(const Vector3& r){rotation=r;}
    void setPosition(float x,float y,float z){position=Vector3(x,y,z);}
    void setRotation(float x,float y,float z){rotation=Vector3(x,y,z);}
    // Movement in world units on the world axes, consistent with the original API.
    void moveForward(int distance){position.z=fixedClamp(int64_t(position.z)+int64_t(distance)*FIXED_ONE);}
    void moveRight(int distance){position.x=fixedClamp(int64_t(position.x)+int64_t(distance)*FIXED_ONE);}
    void moveUp(int distance){position.y=fixedClamp(int64_t(position.y)+int64_t(distance)*FIXED_ONE);}
    Matrix4 getViewMatrix() const;
    bool isInView(const Vector3& point) const {
        const auto p=getViewMatrix()*point;
        return p.z>=nearPlane && p.z<=farPlane;
    }
};
