#include "Matrix4.h"
#include <cmath>
Matrix4::Matrix4() : data{} {}
Matrix4 Matrix4::identity() {
    Matrix4 m;
    for(int i=0;i<4;i++) m.data[i][i]=FIXED_ONE;
    return m;
}
Matrix4 Matrix4::multiply(const Matrix4& b) const {
    Matrix4 m;
    // Most scene transforms are affine: 3x3 rotation/scale + translation.
    const bool affine = data[3][0]==0 && data[3][1]==0 && data[3][2]==0 && data[3][3]==FIXED_ONE &&
        b.data[3][0]==0 && b.data[3][1]==0 && b.data[3][2]==0 && b.data[3][3]==FIXED_ONE;
    for(int i=0;i<(affine?3:4);i++) for(int j=0;j<4;j++) {
        int64_t sum = fixedProduct(data[i][0],b.data[0][j])+
                      fixedProduct(data[i][1],b.data[1][j])+
                      fixedProduct(data[i][2],b.data[2][j]);
        sum += affine ? (j==3 ? data[i][3] : 0) : fixedProduct(data[i][3],b.data[3][j]);
        m.data[i][j]=fixedClamp(sum);
    }
    if(affine) m.data[3][3]=FIXED_ONE;
    return m;
}
Vector3 Matrix4::multiply(const Vector3& v) const {
    Vector3 p;
    int32_t* dst[3]={&p.x,&p.y,&p.z};
    for(int i=0;i<3;i++) {
        *dst[i]=fixedClamp(fixedProduct(data[i][0],v.x)+fixedProduct(data[i][1],v.y)+fixedProduct(data[i][2],v.z)+data[i][3]);
    }
    return p;
}
Matrix4 Matrix4::operator*(const Matrix4& b) const { return multiply(b); }
Vector3 Matrix4::operator*(const Vector3& v) const { return multiply(v); }
Matrix4& Matrix4::operator*=(const Matrix4& b){return *this=multiply(b);}
Matrix4 Matrix4::translation(int32_t x,int32_t y,int32_t z){auto m=identity();m.data[0][3]=x;m.data[1][3]=y;m.data[2][3]=z;return m;}
Matrix4 Matrix4::scale(int32_t x,int32_t y,int32_t z){auto m=identity();m.data[0][0]=x;m.data[1][1]=y;m.data[2][2]=z;return m;}
Matrix4 Matrix4::rotationX(int32_t a){auto m=identity();auto s=fixedSin(a),c=fixedCos(a);m.data[1][1]=c;m.data[1][2]=-s;m.data[2][1]=s;m.data[2][2]=c;return m;}
Matrix4 Matrix4::rotationY(int32_t a){auto m=identity();auto s=fixedSin(a),c=fixedCos(a);m.data[0][0]=c;m.data[0][2]=s;m.data[2][0]=-s;m.data[2][2]=c;return m;}
Matrix4 Matrix4::rotationZ(int32_t a){auto m=identity();auto s=fixedSin(a),c=fixedCos(a);m.data[0][0]=c;m.data[0][1]=-s;m.data[1][0]=s;m.data[1][1]=c;return m;}
Matrix4 Matrix4::transpose() const{Matrix4 m;for(int i=0;i<4;i++)for(int j=0;j<4;j++)m.data[i][j]=data[j][i];return m;}
// +Z forward, +Y up, column vectors. Matrix-vector operator is affine only.
Matrix4 Matrix4::getViewMatrix(const Vector3& p,const Vector3& target,const Vector3& up){
    auto z=normalizeVector(target-p),x=normalizeVector(up*z),y=z*x;
    Matrix4 m=identity();
    Vector3 axes[3]={x,y,z};
    for(int i=0;i<3;i++){m.data[i][0]=axes[i].x;m.data[i][1]=axes[i].y;m.data[i][2]=axes[i].z;m.data[i][3]=fixedClamp(-int64_t(scalarProduct(axes[i],p)));}
    return m;
}
Matrix4 Matrix4::perspective(int32_t f,int32_t a,int32_t n,int32_t z){return getProjectionMatrix(fixedToFloat(f),fixedToFloat(a),fixedToFloat(n),fixedToFloat(z));}
Matrix4 Matrix4::getProjectionMatrix(float f,float a,float n,float z){
    Matrix4 m;
    if(!(f>0 && f<180 && a>0 && n>0 && z>n)) return m;
    float q=1/std::tan(f*0.008726646259971648f);
    m.data[0][0]=fixedFromFloat(q/a);m.data[1][1]=fixedFromFloat(q);
    m.data[2][2]=fixedFromFloat(z/(z-n));m.data[2][3]=fixedFromFloat(-n*z/(z-n));m.data[3][2]=FIXED_ONE;
    return m;
}
